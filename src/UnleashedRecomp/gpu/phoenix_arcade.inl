// Included within TitanNative. The guest still owns stage time, pause, checkpoint
// requests and the Results event. The frame snapshot has no guest memory pointers.
static void clearPlayerDraws();
namespace PhoenixArcade
{
struct Runtime
{
    Phoenix::Data data{GetGamePath() / "SoloGaia" / "Phoenix.bin"};
    Phoenix::Audio audio{data};
    Phoenix::Scene scene{data};
    std::mutex lock;
    Phoenix::Session session, snapshot;
    std::chrono::steady_clock::time_point last;
    Rig phoenix, minions[4];
    std::unique_ptr<Phoenix::NightFloor> floors[4];
    unsigned loaded = 0;
    std::streampos musicOffset[2]{};
    unsigned songTrial = 0;
    M camera, projection;
    V player;
    // Render-thread state from the same pose that populated the world.
    V emitterChest;
    float emitterSize = 0;
    V flightDir = v(0,0,-1);
    bool flightPass = false;
    M strokeOrientation;
    int strokeTick = -1;
    float strokeScale = 1;
    V strokeCenter;
    Runtime()
    {
        File f("SoloGaia/Phoenix.bin");
        f.seekg(data.rigOffset);
        phoenix.read(f);
        phoenix.readClips(f);
        if (phoenix.N != 218 || !phoenix.id.contains("Hip") || !phoenix.clips.contains("dead") ||
            !phoenix.clips.contains("landing_storm") || !phoenix.clips.contains("storm"))
            throw runtime_error("Incomplete Phoenix skeleton");
    }
    // Keep the additional terrain and animation banks off the standard
    // Phoenix path. The simulation calls this only between live stages.
    static const char *bankFor(unsigned route)
    {
        return route >= 4 ? "SoloGaia/Duel.bin" : "SoloGaia/Night.bin";
    }
    // Duel.bin contains the original actor and Reference translations.
    // Prepare only Petra, once, so blending always sees continuous local keys.
    static void prepareGuardian(Rig &rig)
    {
        using Phoenix::ease;
        constexpr float size=Phoenix::Fight::GuardianSize;
        const int ref=rig.id.at("Reference"),hip=rig.id.at("Hips");
        auto keys=[&](const char *name,auto apply){
            auto &take=rig.clips.at(name);
            for(size_t k=0;k<take.size();k+=rig.N)
                apply(take.data()+k,float(2*(k/rig.N)));
        };
        keys("enter",[&](Pose *p,float t){
            // The model's linear return to zero is an export offset. The
            // Reference track supplies the fall, then the fight supplies
            // world travel from touchdown through the single forward step.
            p[0].p.z=t<34.f?-40.8048f/size:-p[ref].p.z;
        });
        // The start clip ends crouched over the hammer. Use the actual
        // lift and re-grip instead of dissolving directly to the idle pose.
        rig.clips["introRecover"]=rig.clips.at("hammer");
        keys("introRecover",[&](Pose *p,float){p[0].p.z=-p[ref].p.z;});
        keys("walk",[&](Pose *p,float){
            // The world root travels this distance in stepGuardian.
            p[ref].p.z=-p[0].p.z;
        });
        keys("charge",[&](Pose *p,float){
            // The wind-up ends nine units behind the loop's local origin.
            p[ref].p.z=-p[0].p.z;
        });
        using Fight=Phoenix::Fight;
        using Move=Fight::Move;
        // Keep the impact's actor offset and the original animated
        // Reference, hip and leg keys. The simulation now carries the
        // final step, so remove just its share in local space.
        auto carry=[&](const char *name,Move move){
            const auto motion=Fight::followThrough(move);
            auto anchor=rig.clips.at(name).at(int(motion.impact/2)*rig.N).p;
            keys(name,[&](Pose *p,float t){
                if(t<motion.impact)return;
                auto local=motion.step*(motion.fraction(t)/size);
                p[0].p.z=anchor.z-local.z;
                p[0].p.x=anchor.x-local.x;
            });
        };
        keys("storm",[&](Pose *p,float t){
            if(t<64.f)return;
            auto motion=Fight::followThrough(Move::Storm);
            p[0].p.z=(-6.097f-motion.step.z*motion.fraction(t))/size;
        });
        keys("hammer",[&](Pose *p,float t){
            if(t>=92.f)p[0].p.z-=1.94f*(1-ease((t-92.f)/10.f))/size;
        });
        keys("leap",[&](Pose *p,float t){
            if(t<62.f)return;
            // Takeoff, somersault and landing were authored in three
            // coordinate systems. Fit their pelvis to one ballistic arc.
            // Keep every local rotation, including the rotation of the flip.
            if(t>=104.f){
                p[ref].p.y=-p[0].p.y;
                return;
            }
            float u=(t-62.f)/42.f;
            float h=std::lerp(4.6f,3.92f,u)+4.f*21.5f*u*(1-u);
            p[ref].p.y=h/size-p[0].p.y-p[hip].p.y;
            // Keep horizontal travel on the simulated launch/landing path.
            float drift=std::lerp(2.5f,2.38f,u);
            p[ref].p.z=drift/size-p[0].p.z-p[hip].p.z;
            float across=std::lerp(1.22f,-4.82f,ease(u));
            p[ref].p.x=across/size-p[0].p.x-p[hip].p.x;
        });
        carry("hammer",Move::Hammer);
        carry("leap",Move::Leap);
        carry("fist",Move::Fist);
    }
    void loadTrials(unsigned route)
    {
        if (!route || (route & (route-1)) || route > 8)
            throw runtime_error("Invalid trial route");
        if (loaded & route) return;
        const bool city = route >= 4;
        const int pair = city ? 2 : 0;
        const unsigned slot = route == 1 ? 0 : route == 2 ? 1 : route == 4 ? 2 : 3;
        const auto path = bankFor(route);
        Phoenix::Data::File f(GetGamePath() / path);
        if (f.number(~0u) != 0x3154474eu)
            throw runtime_error("Invalid night stage");
        data.readGeometry(f,route);
        const char *arenas[]={"ap/arena","ho/arena","ny/arena","dg/arena"};
        floors[slot] = std::make_unique<Phoenix::NightFloor>(data.meshes.at(arenas[slot]));
        if (!(loaded & (city ? 12u : 3u))) {
            File clips(path);
            clips.seekg(f.tellg());
            for (int i=pair; i<pair+2; ++i) {
                auto &rig=minions[i];
                rig.read(clips);
                rig.readClips(clips);
                if(i==3)prepareGuardian(rig);
                if (city ? !rig.clips.contains("enter") :
                    (!rig.id.contains("Hips") || !rig.clips.contains("guard") || !rig.clips.contains("strike")))
                    throw runtime_error("Incomplete trial motion");
            }
            if (!city) {
                if (!minions[0].id.contains("Club") || !minions[0].clips.contains("spin") ||
                    !minions[1].clips.contains("jump"))
                    throw runtime_error("Incomplete night attack set");
                // Mirror the punch in the original bind frames once. A reflected
                // model swaps the idle foot, face and lighting on every other hit.
                // Both takes now blend into the exact same unmirrored guard.
                auto &mother=minions[1];
                auto &right=mother.clips.at("strike");
                auto &left=mother.clips["strikeLeft"];
                left.resize(right.size());
                std::array<int,256> paired{};
                std::array<M,256> mirror{};
                M flip=XMMatrixScaling(-1,1,1);
                for (int i=0;i<mother.N;++i)
                {
                    S name=mother.name[i];
                    if (name.ends_with("_L")) name.back()='R';
                    else if (name.ends_with("_R")) name.back()='L';
                    paired[i]=mother.id.at(name);
                    // Bind translations cancel by symmetry. Extract the local
                    // reflection at each end of the parent-child transform.
                    M r=XMMatrixInverse(nullptr,mother.inv[paired[i]])*flip*mother.inv[i];
                    r.r[3]=XMVectorSet(0,0,0,1);
                    mirror[i]=r;
                }
                for (size_t j=0;j<right.size();++j)
                {
                    int i=int(j%mother.N), parent=mother.parent[i];
                    auto &src=right[j-i+paired[i]];
                    auto &dst=left[j];
                    const auto &parentFlip=parent<0 ? flip : mirror[parent];
                    M rotation=mirror[paired[i]]*XMMatrixRotationQuaternion(XMLoadFloat4(&src.q))*parentFlip;
                    XMStoreFloat4(&dst.q,XMQuaternionNormalize(XMQuaternionRotationMatrix(rotation)));
                    XMStoreFloat3(&dst.p,XMVector3TransformNormal(XMLoadFloat3(&src.p),parentFlip));
                    dst.s=src.s;
                }
            }
            f.seekg(clips.tellg());
            if (f.number(~0u) != 0x31584653u)
                throw runtime_error("Missing trial sounds");
            for (unsigned i = f.number(96); i--;) {
                auto name = f.name();
                auto count = f.number(1600000);
                if (!name.starts_with("trial/") || (count & 1))
                    throw runtime_error("Invalid night stage sound");
                if (data.audio.contains(name)) f.seekg(std::streamoff(count)*2,std::ios::cur);
                else f.readArray(data.audio[name], count);
            }
            musicOffset[city] = f.tellg();
        }
        loaded |= route;
    }
    void selectMusic(unsigned route)
    {
        if (route == songTrial) {
            audio.reset();
            return;
        }
        Phoenix::TrialSong next;
        if (route) {
            Phoenix::Data::File f(GetGamePath() / bankFor(route));
            f.seekg(musicOffset[route>=4]);
            next = Phoenix::readTrialSong(f, route>=4 ? route/4 : route);
        }
        audio.setSong(std::move(next), route);
        songTrial = route;
    }
    Phoenix::Fight state()
    {
        lock_guard guard(lock);
        return snapshot.fight;
    }
};
static bool pendingWorld = false, drawingPlayer = false;
static bool stageTarget();
static void prepareAssets();
static void resolveStroke();
static Runtime *runtime = nullptr; // Same lifetime as the shared Titan stage bank.
static atomic<bool> active{false}, renderError{false}, ready{false}, holdResults{false};
// Owned by the video thread. The director acknowledges Cleared on a later
// update, so the reveal begins only after TitanOnResults becomes true.
static std::uint64_t rankStart = 0;
// Exclude the shield director's last idle frame before the fly-in.
static bool resultEntered = false;
#if defined(_WIN32)
// Request the CPU-only bank as soon as the stage is selected. Opening the
// files on the first update instead would leave the GPU idle throughout
// both the read and the subsequent device upload. Only step() consumes
// the future and publishes the initialized runtime to the mixer and renderer.
static auto &stageLoad()
{
    static auto bank = std::async([] { return std::make_unique<Runtime>(); });
    return bank;
}

using TrialClock = std::chrono::steady_clock;
static std::atomic<TrialClock::rep> trialBoundary{0};
static void trialDeadline(TrialClock::time_point &base, TrialClock::time_point now, bool paced)
{
    static Phoenix::TrialCadence cadence;
    if (!paced || !PhoenixRoute::trial || Config::FPS != 60 || Config::VSync)
    {
        cadence = {};
        trialBoundary.store(0, std::memory_order_relaxed);
        return;
    }
    // Adjust only the next deadline. The director gets the actual clock.
    using namespace std::chrono;
    auto stamp = now.time_since_epoch();
    auto offset = cadence.advance(duration_cast<nanoseconds>(stamp).count());
    base = now - duration_cast<TrialClock::duration>(nanoseconds(offset));
    trialBoundary.store(stamp.count(), std::memory_order_relaxed);
}

static bool paceFrames()
{
    if (App::s_isLoading) return false;
    // Perfect Dark Gaia shares this 60 Hz Windows presentation path across
    // the shield and the final battle. The custom routes share its archive
    // name, but have their own readiness checks and Results timing.
    if (!PhoenixRoute::selected && !DragoonRoute::selected && ArcadeMusic::superGaia.load())
        return true;
    return (active || holdResults) && ready && !PhoenixRoute::awaitingScene;
}

// Only for the 60 Hz, unsynced presentation path. Avoid yielding the
// last few milliseconds of every frame to another thread. A relative
// timer leaves a short guard for wake-up jitter, without changing the
// system timer period, boosting priority or spinning for the full wait.
static bool waitForFrame(std::chrono::steady_clock::time_point deadline)
{
    using namespace std::chrono;
    struct Timer
    {
        HANDLE handle = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                               TIMER_MODIFY_STATE | SYNCHRONIZE);
        ~Timer()
        {
            if (handle)
                CloseHandle(handle);
        }
    };
    static thread_local Timer timer;
    if (!timer.handle)
        return false;
    auto delay = deadline - steady_clock::now() - microseconds(800);
    if (delay >= microseconds(1))
    {
        LARGE_INTEGER due;
        due.QuadPart = -duration_cast<nanoseconds>(delay).count() / 100;
        if (!SetWaitableTimer(timer.handle, &due, 0, nullptr, nullptr, FALSE))
            return false;
        WaitForSingleObject(timer.handle, INFINITE);
    }
    while (steady_clock::now() < deadline)
        YieldProcessor();
    return true;
}
#endif
static bool visible()
{
    if (!PhoenixRoute::selected || (App::s_isLoading && !TitanOnResults()))
        holdResults = false;
    return active || holdResults;
}

static void resetAttempt()
{
    auto &r = *runtime;
    PhoenixRoute::hud = PhoenixRoute::Hud::Intro;
    gauge = 100.f;
    nativeBoost = false;
    r.session = {};
    r.session.fight.timing = TitanFlight::AttackTiming::fresh();
    r.session.fight.startTrial(PhoenixRoute::trial);
    r.last = std::chrono::steady_clock::now();
    // Publish the entrance while the native loading screen still owns
    // the frame. Its release may precede the next director update.
    lock_guard guard(r.lock);
    r.snapshot = r.session;
}

static bool step(bool start, unsigned (*poll)(float *, float *, float *, float *), float effects)
{
    using Clock = std::chrono::steady_clock;
    if (start)
    {
        try
        {
            if (!current)
                current = new View;
            if (!runtime)
#if defined(_WIN32)
                runtime = stageLoad().valid() ? stageLoad().get().release() : new Runtime;
#else
                runtime = new Runtime;
#endif
            if (PhoenixRoute::trial && !(runtime->loaded & PhoenixRoute::trial))
            {
                runtime->loadTrials(PhoenixRoute::trial);
                ready = false;
            }
            stageAudio.preload();
            runtime->selectMusic(PhoenixRoute::trial);
        }
        catch (const std::exception &e)
        {
            PhoenixRoute::awaitingScene = false;
            LOGFN("Phoenix: failed to read stage data: {}", e.what());
            abandon = true;
            fighting = false;
            return false;
        }
        clearPlayerDraws();
        holdResults = pendingWorld = false;
        composited = false;
        resetAttempt();
        menu = leaving = abandon = false;
        retryRequested = renderError = finishing = blockPause = false;
        shieldGaugeBeforeEntry = 100.f;
        resultFadeStart = 0;
        sharedGauge = ready.load();
        active = true;
        fighting = true;
    }
    auto &r = *runtime;
    auto &s = r.session;
    if (!active || abandon || renderError || s.fight.phase == Phoenix::Phase::Results)
    {
        if (renderError)
            abandon = true;
        PhoenixRoute::awaitingScene = false;
        holdResults = !abandon && s.fight.phase == Phoenix::Phase::Results;
        active = fighting = sharedGauge = blockPause = finishing = leaving = menu = false;
        gauge = -1.f;
        nativeBoost = false;
        r.audio.flightBoost(false, stageAudio.snd);
        r.audio.suspended = true;
        return false;
    }
    sharedGauge = ready.load();
    Phoenix::Pad pad;
    pad.held = poll(&pad.x, &pad.y, &pad.yaw, &pad.pitch);
    // The first visible scene starts at key zero. Loading time and the
    // initial device-local transfer must never advance the animation.
    const bool suspended = leaving || App::s_isLoading || (pad.held & Phoenix::Blur) || !ready || PhoenixRoute::awaitingScene;
    const bool pause = menu || suspended;
    auto now = Clock::now();
    bool pacedTrial = false;
#if defined(_WIN32)
    // The command-list fence separates the preceding present from this
    // director call. Consume each timestamp once. Leave other frame caps,
    // VSync, regular Phoenix play and the mobile clock alone.
    if (s.fight.trial && Config::FPS == 60 && !Config::VSync)
    {
        const auto stamp = trialBoundary.exchange(0, std::memory_order_relaxed);
        const auto boundary = Clock::time_point(Clock::duration(stamp));
        if (stamp && boundary > r.last && boundary <= now)
        {
            now = boundary;
            pacedTrial = true;
        }
    }
#endif
    double dt = std::chrono::duration<double>(now - r.last).count();
    r.last = now;
    r.audio.effectsGain = effects;
    r.audio.musicGain = .64f * float(Config::MusicVolume);
    // Do not catch up the animation for time spent waiting on the first
    // scene or a paused frame. Keep the mouth, camera and audio in phase.
    if (r.audio.suspended.exchange(suspended))
        dt = std::min(dt, 1. / 60.);
    if ((!pause || respawn == Respawn::Loading) && retryRequested.exchange(false))
    {
        resetAttempt();
        s.previous = pad.held;
        r.audio.reset();
        dt = 0;
    }
    if (pause)
    {
        s.suspend(pad.held);
        return true;
    }
    s.japanese = Config::VoiceLanguage.Value == EVoiceLanguage::Japanese;
    const auto *arena = (s.fight.cityTrial || s.fight.trial == 2) && r.floors[s.fight.trialSlot()] ?
        &r.floors[s.fight.trialSlot()]->objects : &r.data.arena;
    s.update(pad, dt, r.audio, arena, pacedTrial);
    if (s.fight.phase == Phoenix::Phase::Fall && s.fight.frame >= Phoenix::Fight::RetryFade)
        respawn = Respawn::Request;
    r.audio.whiteout = s.fight.whiteout();
    // This also rearms the HUD after a fall or a checkpoint restart.
    if (s.fight.phase == Phoenix::Phase::Arrival)
        PhoenixRoute::hud = PhoenixRoute::Hud::Intro;
    else if (PhoenixRoute::hud == PhoenixRoute::Hud::Intro)
        PhoenixRoute::hud = PhoenixRoute::Hud::AwaitTimer;
    nativeBoost=s.fight.boosted && !s.fight.finisher() && s.fight.health && !s.fight.hurt &&
                !s.fight.parry && !s.fight.finishTime;
    r.audio.flightBoost(nativeBoost.load(), stageAudio.snd);
    gauge = float(s.fight.health);
    finishing = s.fight.finishTime != 0;
    blockPause = finishing || s.fight.phase == Phoenix::Phase::Fall;
    {
        lock_guard lock(r.lock);
        r.snapshot = s;
    }
    return true;
}
static V vectorOf(Phoenix::Vec point)
{
    return v(point.x, point.y, point.z);
}
// The existing Titan HUD handles scale, safe area, alignment and both gauges.
static void paint()
{
    if (!visible() || !current || renderError || menu || leaving || !ready)
        return;
    if (holdResults)
    {
        if (!TitanOnResults())
        {
            current->box(0, 0, 1280, 720, 0xffffff);
            return;
        }
        auto now = titanMillis();
        if (!rankStart)
            rankStart = now;
        float white = Phoenix::Fight::revealRank(float(now - rankStart) * .001f);
        if (white > 0)
            current->box(0, 0, 1280, 720, 0xffffff, white);
        return;
    }
    rankStart = 0;
    auto b = runtime->state();
    using P = Phoenix::Phase;
    if (b.phase == P::Arrival)
        return;
    if ((b.phase == P::Down && b.finalRound()) || b.phase == P::Results)
    {
        if (float white = b.whiteout(); white > 0)
            current->box(0, 0, 1280, 720, 0xffffff, white);
        return;
    }
    if (PhoenixRoute::hud == PhoenixRoute::Hud::Visible)
    {
        current->shieldGauge(true, float(b.health), 100, "mat_playscreen_en_005");
        const char *name = b.cityTrial ? (b.wizard() ? "mat_trial_master" : "mat_trial_guardian") :
                           b.trial == 1 ? "mat_trial_titan" : b.trial == 2 ? "mat_trial_mother" : "mat_phoenix_name";
        current->shieldGauge(false, b.bossHealth(), 100, name);
    }

}
} // namespace PhoenixArcade
