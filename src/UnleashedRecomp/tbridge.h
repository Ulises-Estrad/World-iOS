#include <kernel/xam.h>
#include <cpu/guest_stack_var.h>
#include <patches/phoenix_route.h>
#include <patches/dragoon_route.h>
#include <patches/arcade_music.h>
#include "gpu/titan_flight.h"
#include <os/logger.h>
#include <array>
#include <atomic>

// The shield actor still owns SuperSonic's effect manager. Its normal
// parallel update also drives autopilot and health drain, so dispatch just
// the stock boost enter/exit on the actor's own update thread.
extern bool SuperFlightBoost();
static void UpdateSuperFlightEffects(uint32_t actor, uint8_t *base)
{
    if (!PPC_LOAD_U32(actor+712)) return;
    const bool requested=SuperFlightBoost();
    const bool playing=PPC_LOAD_U32(actor+800)!=0;
    if (requested==playing) return;
    if (requested)
        GuestToHostFunction<void>(sub_8244CDD0,actor);
    else
        GuestToHostFunction<void>(sub_8244A558,actor);
}
// The guest director requests entry and consumes the result on its own update thread.
enum class TitanPhase : unsigned
{
    Idle,
    Pending,
    Fighting,
    StageClosed,
    Cinematic,
    Cleared,
    Ranked
};
static std::atomic<TitanPhase> titanPhase{TitanPhase::Idle};
static std::atomic<unsigned> titanDirector{0};
static std::atomic<bool> titanAwaitingDirector{false};
static std::atomic<bool> titanResults{false};
static std::atomic<bool> titanImproved{false};
bool TitanImprovedTime() { return titanImproved.load(); }
extern bool TitanFinishing();
static std::atomic<float> titanFinishTime{-1.f};
static SuperRecords::Clock titanClock;
static bool shieldIntro=false;
static void SetStageClock(SWA::CGameDocument *doc,float seconds)
{
    // Native HUD and result getter both consume the member at +0x5c.
    if (!doc || !doc->m_pMember) return;
    auto *member = reinterpret_cast<uint8_t *>(doc->m_pMember.operator->());
    be<float> time=seconds;
    std::memcpy(member+0x5c,&time,sizeof(time));
}
bool TitanOnResults()
{
    return titanResults.load();
}

// The guest dispatches particle births synchronously inside the effect
// update. Keep the update itself, including its lifetime and cleanup, and
// let existing particles expire. No changes to shared particle archives.
static thread_local bool skipArenaBirths = false;
PPC_FUNC_IMPL(__imp__sub_82E8A838);
PPC_FUNC(sub_82E8A838)
{
    const bool previous = skipArenaBirths;
    // CEffect stores its shared name at +0x60.
    const auto name = PhoenixRoute::selected ? PPC_LOAD_U32(ctx.r3.u32 + 0x60) : 0u;
    skipArenaBirths = name && PhoenixRoute::hiddenArenaEffect(reinterpret_cast<const char *>(base + name));
    __imp__sub_82E8A838(ctx, base);
    skipArenaBirths = previous;
}

PPC_FUNC_IMPL(__imp__sub_82E92108);
PPC_FUNC(sub_82E92108)
{
    if (!skipArenaBirths)
        __imp__sub_82E92108(ctx, base);
}

// Loading a bank polls the CRI worker until the package and cue sheet are
// ready. Register the results music for both bosses alongside the clear jingle
// during stage loading. The original director still owns playback and teardown.
PPC_FUNC_IMPL(__imp__sub_82E5B7C8);
PPC_FUNC(sub_82E5B7C8)
{
    if ((PhoenixRoute::selected || DragoonRoute::selected) && ctx.r5.u32 && !ctx.r6.u32)
    {
        const auto name = reinterpret_cast<const char *>(base + ctx.r5.u32);
        const bool preload = std::strcmp(name, "bgm_jingle_bossclear") == 0;
        const bool results = TitanOnResults() && std::strcmp(name, PhoenixRoute::resultBank) == 0;
        if (preload || results)
        {
            const auto owner = ctx.r3.u32, device = ctx.r4.u32;
            auto read = [&](uint32_t p) { return PPC_LOAD_U32(p); };
            auto matches = [&](uint32_t p) {
                return p && std::strcmp(reinterpret_cast<const char *>(base + p), PhoenixRoute::resultBank) == 0;
            };
            if (preload)
                __imp__sub_82E5B7C8(ctx, base);
            if (PhoenixRoute::hasResultBank(read(owner), read, matches))
                return;
            if (preload)
            {
                guest_stack_var<std::array<char, 16>> bank;
                static_assert(sizeof(PhoenixRoute::resultBank) <= sizeof(*bank));
                std::memcpy(bank->data(), PhoenixRoute::resultBank, sizeof(PhoenixRoute::resultBank));
                GuestToHostFunction<void>(__imp__sub_82E5B7C8, owner, device, bank->data(), 0u);
                return;
            }
        }
    }
    __imp__sub_82E5B7C8(ctx, base);
}

extern "C" void SoloTitanBegin(unsigned owner)
{
    titanImproved = false;
    titanFinishTime = -1.f;
    DragoonRoute::clearTicks = -1;
    titanResults = false;
    titanAwaitingDirector = false;
    titanDirector = owner;
    titanPhase = TitanPhase::Pending;
}
// The host resets its combat before the native reload constructs the new
// shield. Keep the handoff armed independently until that factory runs.
void TitanExpectDirector()
{
    titanAwaitingDirector = !PhoenixRoute::selected && !DragoonRoute::selected &&
                            titanPhase == TitanPhase::Fighting;
}
extern "C" void SoloTitanRebuilt(unsigned owner)
{
    if (owner && titanPhase == TitanPhase::Fighting && titanAwaitingDirector.exchange(false))
    {
        LOGFN("Titan: restart director {} -> {}", titanDirector.load(), owner);
        titanDirector = owner;
    }
}
extern "C" int SoloTitanState(unsigned owner)
{
    if (titanDirector != owner)
        return 0;
    auto state = titanPhase.load();
    if (state == TitanPhase::Cleared)
    {
        titanResults = true;
        titanPhase = TitanPhase::Ranked;
        return 2;
    }
    return state == TitanPhase::Idle ? 0 : 1;
}
static unsigned TitanInput(float *x, float *y, float *yaw, float *pitch)
{
    XAMINPUT_STATE input{};
    XamInputGetState(0, 0x5449544e, &input);
    auto &g = input.Gamepad;
    ByteSwapInplace(g.wButtons);
    ByteSwapInplace(g.sThumbLX);
    ByteSwapInplace(g.sThumbLY);
    *x = g.sThumbLX / 32768.f;
    *y = g.sThumbLY / 32768.f;
    ByteSwapInplace(g.sThumbRX);
    ByteSwapInplace(g.sThumbRY);
    // The native input path has already resolved keyboard bindings, focus and
    // gamepad restrictions. Invert only the manual view, never stick movement.
    *yaw = g.sThumbRX / (Config::HorizontalCamera == ECameraRotationMode::Reverse ? -32768.f : 32768.f);
    *pitch = g.sThumbRY / (Config::VerticalCamera == ECameraRotationMode::Reverse ? -32768.f : 32768.f);
    const auto btn = g.wButtons;
    unsigned result = 0;
    if (btn & XAMINPUT_GAMEPAD_A)
        result |= 1;
    constexpr auto shoulders = XAMINPUT_GAMEPAD_LEFT_SHOULDER | XAMINPUT_GAMEPAD_RIGHT_SHOULDER;
    if ((btn & shoulders) == shoulders)
        result |= 8;
    if (btn & XAMINPUT_GAMEPAD_B)
        result |= 2;
    if (btn & XAMINPUT_GAMEPAD_Y)
        result |= 4;
    if ((btn & XAMINPUT_GAMEPAD_X) || g.bRightTrigger > 30)
        result |= 16;
    if (btn & XAMINPUT_GAMEPAD_RIGHT_THUMB)
        result |= TitanFlight::Recenter;
    if (!GameWindow::s_isFocused)
        result |= 128;
    return result;
}
static unsigned practiceOwner = 0, practiceFrames = 0;
static bool CheckTitan()
{
    extern bool StepBattle(bool, unsigned (*)(float *, float *, float *, float *), float);
    extern bool TitanMenuActive();
    extern bool TitanAborted();
    auto state = titanPhase.load();
    if (state == TitanPhase::Ranked)
    {
        practiceFrames = 0;
        if (App::s_isLoading)
        {
            titanDirector = 0;
            titanPhase = TitanPhase::Idle;
        }
        return false;
    }
    // Keep the shield scene hidden until the results wipe finishes. The first
    // loading frame still contains its gauge and the departing stage camera.
    if (state == TitanPhase::Idle && titanResults.load() &&
        (!App::s_isLoading || !ArcadeMusic::superGaia.load()))
        titanResults = false;
    if (state != TitanPhase::Fighting && state != TitanPhase::Pending)
    {
        // On shield death the native retry builds a new director. Suppress
        // the few setup ticks it inherits before its countdown starts.
        if (shieldIntro && state==TitanPhase::Idle && ArcadeMusic::superGaia && !App::s_isLoading)
        {
            auto *doc=SWA::CGameDocument::GetInstance();
            if (doc && doc->m_pMember)
            {
                be<float> t;
                std::memcpy(&t,reinterpret_cast<uint8_t *>(doc->m_pMember.operator->())+0x5c,4);
                if (float(t)>.20f) shieldIntro=false;
                else if (float(t)>0) { SetStageClock(doc,0); shieldIntro=false; }
            }
        }
        return false;
    }
    const bool start = state == TitanPhase::Pending;
    if (start)
    {
        titanClock={};
        shieldIntro=false;
        LOGN("Titan: starting battle on the game thread.");
        titanPhase = TitanPhase::Fighting;
        practiceFrames = 0;
    }
    // RequestStartLoading starts the arrow wipe. Its uncovered pixels still
    // belong to the outgoing stage until the game releases that document.
    extern void TitanUpdateExit(bool, const void *);
    auto *scene = SWA::CGameDocument::GetInstance();
    TitanUpdateExit(App::s_isLoading, scene);
    if (StepBattle(start, TitanInput, Config::EffectsVolume))
    {
        extern int TitanAttempt(bool &,bool &,int &);
        bool approaching=false,resetting=false;
        int retryTicks=-1;
        int attempt=TitanAttempt(approaching,resetting,retryTicks);
        if (scene && scene->m_pMember)
        {
            auto *member=reinterpret_cast<const uint8_t *>(scene->m_pMember.operator->());
            be<float> raw;
            std::memcpy(&raw,member+0x5c,4);
            // Save the shield clear before the glide or a new document can advance the clock.
            if (start && attempt<0) titanClock.checkpoint=float(raw);
            const float seconds=titanClock.sample(float(raw),attempt,approaching,resetting,TitanFinishing(),retryTicks);
            extern void TitanRetryTime(float);
            TitanRetryTime(retryTicks>=0 ? seconds : -1.f);
            if (attempt>=0 || resetting || retryTicks>=0 || TitanFinishing()) SetStageClock(scene,seconds);
            if (TitanFinishing() && titanFinishTime.load()<0)
            {
                titanFinishTime=seconds;
                if (attempt>=0) DragoonRoute::clearTicks=attempt;
            }
        }
        return !TitanMenuActive();
    }
    titanAwaitingDirector = false;
    if (TitanAborted())
    {
        titanDirector = 0;
        titanPhase = TitanPhase::Idle;
    }
    else
    {
        if ((PhoenixRoute::selected || DragoonRoute::selected) && titanFinishTime.load()>=0)
        {
            using SuperRecords::Slot;
            const auto slot=DragoonRoute::selected ? Slot::Dragoon : PhoenixRoute::trial==1 ?
                Slot::Titan : PhoenixRoute::trial==2 ? Slot::Mother : PhoenixRoute::trial==4 ?
                Slot::Master : PhoenixRoute::trial==8 ? Slot::Guardian : Slot::Phoenix;
            bool improved=false;
            if (!SuperRecords::record(GetSaveFilePath(true),slot,DragoonRoute::clearTicks.load(),&improved))
                LOGN_WARNING("Could not save the Super Sonic boss record.");
            titanImproved=improved;
        }
        // StepBattle has destroyed the combat session. Only the final clock
        // and record survive. The player must acknowledge the end of play
        // before handing off to the movie, never restart its flight update.
        titanPhase = DragoonRoute::selected ? TitanPhase::StageClosed : TitanPhase::Cleared;
    }
    return false;
}
extern "C" bool PracticeTitan(unsigned owner)
{
    static bool practice = std::getenv("ARCADE_TITAN_PRACTICE") != nullptr;
    if (PhoenixRoute::selected || DragoonRoute::selected) return false;
    if (!practice || titanPhase != TitanPhase::Idle)
    {
        if (!practice && owner!=practiceOwner && titanPhase==TitanPhase::Idle)
        {
            practiceOwner=owner;
            shieldIntro=true;
        }
        return false;
    }
    if (owner != practiceOwner)
    {
        practiceOwner = owner;
        practiceFrames = 0;
    }
    return ++practiceFrames >= 520;
}

// Standalone fights own a Super Sonic player without a shield director.
// The active actor is also a native message sender. Never retain a guest
// context or dispatch through an actor saved before a retry.
static bool UpdateSuperPlayer(PPCContext& ctx, uint8_t* base)
{
    extern bool TitanLiveActive();
    extern bool TitanTakeDeath();
    extern void SoloGaiaRank(PPCContext&, uint8_t*);
    const unsigned actor = ctx.r3.u32;
    if ((PhoenixRoute::selected || DragoonRoute::selected) && ArcadeMusic::superGaia)
    {
        if (titanPhase == TitanPhase::Idle && !titanResults && ArcadeMusic::standalonePending.exchange(false))
            SoloTitanBegin(actor);
        auto expected = TitanPhase::StageClosed;
        if (titanPhase.compare_exchange_strong(expected, TitanPhase::Cinematic))
        {
            titanDirector = 0;
            Story::requested = Story::Movie::Awakening;
            return true;
        }
        if (expected == TitanPhase::Cinematic) return true;
        expected = TitanPhase::Cleared;
        if (titanPhase.compare_exchange_strong(expected, TitanPhase::Ranked))
        {
            titanResults = true;
            SoloGaiaRank(ctx,base);
            return true;
        }
    }
    if (!TitanLiveActive()) return false;
    const auto player = PPC_LOAD_U32(actor + 196);
    if (player && TitanTakeDeath())
    {
        // Same life update and MsgChangeStageMode(1) as the native death
        // state. Pause > Restart has a separate, explicit reset path.
        TitanExpectDirector();
        GuestToHostFunction<void>(sub_823212D8, player);
    }
    else UpdateSuperFlightEffects(actor,base);
    return true;
}

// Stage BGM has separate players for the stage, clear jingle and results.
// Only delay the initial play request, leaving the cue sheets registered.
PPC_FUNC_IMPL(__imp__sub_82B4B9D8);
PPC_FUNC(sub_82B4B9D8)
{
    auto film = Story::nextStage.load();
    if (film == Story::Movie::None) film = Story::requested.load();
    if (!Story::stageMusic.defer(ctx.r3.u32, film, Story::ranGaia))
        __imp__sub_82B4B9D8(ctx, base);
}

PPC_FUNC_IMPL(__imp__sub_82B4B980);
PPC_FUNC(sub_82B4B980)
{
    Story::stageMusic.cancel(ctx.r3.u32);
    __imp__sub_82B4B980(ctx, base);
}

PPC_FUNC_IMPL(__imp__sub_82B48C78);
PPC_FUNC(sub_82B48C78)
{
    const auto controller = ctx.r3.u32;
    if (Story::stageMusic.take(controller, App::s_isLoading))
        GuestToHostFunction<void>(sub_82B4B9D8, controller);

    // CSoundBGMActSonic and Standard use the same three players. Start
    // the retail clear fade (82B48E38 / 82B4BB78) at the final hit, then
    // stop just the stage voice once its own envelope reaches zero.
    static bool stopped = false;
    if (!DragoonRoute::selected || !TitanFinishing()) stopped = false;
    else if (!stopped)
    {
        const auto data = PPC_LOAD_U32(controller + 156);
        if (data && PPC_LOAD_U32(data + 80) == 1)
        {
            if (PPC_LOAD_U32(data + 48))
                GuestToHostFunction<void>(sub_82B4E190, data + 40, 0.f, .5f);
            else if (!PPC_LOAD_U32(data + 40) && PPC_LOAD_U32(data))
            {
                GuestToHostFunction<void>(sub_82B4D778, PPC_LOAD_U32(data));
                stopped = true;
            }
        }
    }
    __imp__sub_82B48C78(ctx, base);
}
