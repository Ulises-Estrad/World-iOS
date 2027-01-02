#ifdef NDEBUG
#undef NDEBUG
#endif
#include "phoenix_route.h"
#include "phoenix_scene.h"
#include "phoenix_label.h"
#include "phoenix_timer.h"
#include <cassert>
#include <iostream>
#include <set>

using namespace Phoenix;
// Particle batches sampled from Super Sonic's two combat cameras.
static_assert(playerAuraBatch(160, 255, 230, 128));
static_assert(playerAuraBatch(200, 255, 250, 160));
static_assert(playerAuraBatch(320, 255, 246, 87));
static_assert(playerAuraBatch(400, 255, 246, 87));
static_assert(playerAuraBatch(480, 255, 246, 87));
static_assert(playerAuraBatch(560, 255, 246, 87));
static_assert(!playerAuraBatch(3, 255, 246, 87));
static_assert(!playerAuraBatch(160, 200, 210, 255));
static_assert(!playerAuraBatch(560, 200, 210, 255));
static_assert(!playerAuraBatch(480, 255, 230, 128));
static_assert(PhoenixRoute::hiddenArenaEffect("boss_dg1_map_particle00"));
static_assert(PhoenixRoute::hiddenArenaEffect("boss_dg1_map_prominence01"));
static_assert(PhoenixRoute::hiddenArenaEffect("boss_dg2_barrier_open"));
static_assert(PhoenixRoute::hiddenArenaEffect("boss_dg2_barrier_close"));
static_assert(!PhoenixRoute::hiddenArenaEffect("boss_dg2_barrier_opening"));
static_assert(!PhoenixRoute::hiddenArenaEffect("sp_sonic_forceaura01"));
static_assert(!PhoenixRoute::hiddenArenaEffect("sp_sonic_forceaura02"));
static_assert(!PhoenixRoute::hiddenArenaEffect("sp_sonic_QTE_forceaura02"));
static_assert(!PhoenixRoute::hiddenArenaEffect("sp_sonic_boost"));
static_assert(!PhoenixRoute::hiddenArenaEffect("dot_common1"));

static void checkNightFloor()
{
    // A sloping paving stone, buried triangle and overhead prop.
    Part part{};
    part.vertices.resize(9);
    for (int i=0; i<3; ++i)
    {
        float y = i==0 ? -.5f : (i==1 ? -.9f : .25f);
        part.vertices[i*3].position = {-3,y,-3};
        part.vertices[i*3+1].position = {3,y+(i==0 ? .3f : 0.f),-3};
        part.vertices[i*3+2].position = {0,y,3};
        for (int j=0; j<3; ++j) part.indices.push_back(uint16_t(i*3+j));
    }
    NightFloor court({part});
    assert(std::abs(court.height({0,8,0}) + .425f) < 1e-5f);
    assert(std::abs(court.height({1,-8,0}) + .375f) < 1e-5f);
    assert(std::abs(court.height({-1,0,0}) + .475f) < 1e-5f);
    assert(court.height({24,0,24}) == court.center);
}

static void checkResultMusic()
{
    // Guest addresses are byte offsets. Exercise a bank alongside other
    // sounds and a retry where the package and cue vectors change separately.
    std::array<uint32_t, 128> ram{};
    auto word = [&](uint32_t p) -> uint32_t & { return ram.at(p / 4); };
    auto ready = [&]() {
        return PhoenixRoute::hasResultBank(32, word, [](uint32_t name) { return name == 1; });
    };
    assert(!ready());
    word(32 + 4) = 64;
    word(32 + 16) = 96;
    word(32 + 20) = 112;
    word(96) = 160;
    word(104) = 192;
    word(160 + 4) = 2;
    word(192 + 4) = 1;
    assert(!ready());
    word(64 + 16) = 128;
    word(64 + 20) = 136;
    word(128) = 224;
    word(224 + 16) = 1;
    assert(ready());
    word(32 + 20) = 104;
    assert(!ready());
    word(32 + 20) = 112;
    word(64 + 20) = 128;
    assert(!ready());
    word(64 + 20) = 132;
    assert(!ready());
    word(64 + 20) = 136;
    word(128) = 0;
    assert(!ready());
}

static void checkGaugeName()
{
    // Unique texels let us detect even one shifted or recoloured pixel.
    std::vector<uint32_t> source(256 * 16);
    for (unsigned i = 0; i < source.size(); ++i)
        source[i] = 0xff008000u | i;
    auto label = gaugeName(source, 256, 16);
    assert(label.h == 16 && label.w == 280 && label.pixels.size() == label.w * label.h);
    auto check = [&](int dest, int start, int count) {
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < count; ++x)
                assert(label.pixels[y * label.w + dest + x] == source[y * 256 + start + x]);
    };
    check(40, 74, 17);   // R
    check(124, 156, 6);  // I
    check(159, 40, 17);  // P
    check(197, 119, 17); // O
    check(216, 58, 15);  // E
    check(233, 137, 18); // N
    check(253, 156, 6);  // I
    for (unsigned y = 0; y < label.h; ++y)
        for (unsigned gap : {81u, 154u})
            assert(!label.pixels[y * label.w + gap]);
}
static void checkTimeRow()
{
    // Test the two separators as both individual native sprites and a
    // single batch. Feed in the oversized, low time row from the old preview.
    for (unsigned batch : {4u, 32u})
    {
        std::array<std::array<float, 5>, 32> vertices{};
        for (unsigned i = 0; i < 8; ++i)
        {
            bool colon = i == 2 || i == 5;
            for (unsigned j = 0; j < 4; ++j)
                vertices[i * 4 + j] = {935.f + 29 * i + (j >= 2 ? 29.f : 0.f), j % 2 ? 237.f : 207.f, 1.f,
                                       (colon ? (j >= 2 ? 309.f : 295.f) : (j >= 2 ? 28.f : 0.f)) / 512,
                                       j % 2 ? 29.f / 64 : 0.f};
        }
        auto before = vertices;
        for (unsigned first = 0; first < vertices.size(); first += batch)
            PhoenixRoute::fitResultTime(batch, [&](size_t j) { return vertices[first + j].data(); });
        for (unsigned i = 0; i < vertices.size(); ++i)
        {
            auto v = vertices[i];
            assert(v[0] >= 840 && v[0] <= 1200 && v[1] >= 191 && v[1] <= 227);
            assert(v[2] == before[i][2] && v[3] == before[i][3] && v[4] == before[i][4]);
            if (i % 4 == 0)
            {
                float span = vertices[i + 2][0] - v[0];
                assert(span == (i == 8 || i == 20 ? 10.f : 29.f));
            }
        }
        auto fitted = vertices;
        PhoenixRoute::fitResultTime(vertices.size(), [&](size_t j) { return vertices[j].data(); });
        assert(fitted == vertices);
    }
}

static void checkTurn(int completed)
{
    Fight b;
    b.sonic = {0, 17, 0};
    b.bird = {0, 17, -36};
    b.dives = b.guards = completed;
    b.enter(Phase::Dive);
    while (b.phase == Phase::Dive)
    {
        Pad p{};
        if (b.untilDive() == 9)
            p.tap = Guard;
        b.advance(p);
    }
    assert(b.phase == Phase::Turn && b.guards == completed + 1);
    Vec contact = b.sonic, along = b.look;
    bool crossed = false, inverted = false, rolled = false;
    auto previous = Frame::turn(b);
    while (b.phase == Phase::Turn)
    {
        assert(!b.vulnerable() && b.fireStrength() == 1);
        auto pose = Frame::turn(b);
        assert(dot(cross(pose.x, pose.y), pose.z) > .999f);
        assert(dot(previous.x, pose.x) > .95f && dot(previous.y, pose.y) > .95f);
        if (b.frame == Fight::Inverted)
        {
            assert(dot(b.look, along) < -.99f && pose.y.y < -.99f);
            assert(b.bird.y > contact.y + 20.f);
            inverted = true;
        }
        if (inverted && std::abs(pose.x.y) > .8f)
            rolled = true;
        previous = pose;
        b.advance({});
        crossed |= swept(previous.p - contact, b.bird - contact, .2f);
    }
    assert(crossed && rolled && b.phase == Phase::Dive);
    assert(dot(previous.x, Frame::face(b.bird, b.look).x) > .99f);
    assert(dot(b.look, unit(b.sonic - b.bird)) > .99f);
}
static void checkOpening(Data &data)
{
    Scene scene(data);
    for (float aspect : {4.f / 3, 16.f / 9, 21.f / 9, 32.f / 9})
    {
        Fight b;
        int crests = 0, previous = 0;
        float widest = 0;
        while (b.phase == Phase::Arrival)
        {
            scene.camera.follow(b);
            auto &c = scene.camera;
            // Use a moving, off-axis mouth. Verify the projected ring as the
            // lens shakes, including the seam and the last ultrawide corner.
            scene.mouth = c.eye + c.forward * 10 + c.right + c.up * .7f;
            scene.count = 0;
            scene.cryFront(b, aspect);
            assert(scene.count <= 1);
            int waves = 0;
            if (scene.count)
            {
                const auto &q = scene.commands[0];
                assert(b.roarAge() > 0 && q.refract && !q.card && q.mode == Mode::Alpha);
                assert(data.textures.contains(q.texture));
                for (auto i : q.indices)
                    assert(i < q.vertices.size());
                for (auto &v : q.vertices)
                {
                    auto d = v.p - c.eye;
                    float depth = dot(d, c.forward);
                    assert(depth > .12f && depth < 10 && v.v >= 0 && v.v <= 1);
                    assert(v.u == -1 || v.u == 1);
                    float half = depth * std::tan(c.fov * (Pi / 360));
                    widest = std::max(widest, dot(d, c.right) / half);
                }
                for (int pulse : Fight::Pulses)
                    waves += b.roarAge() > pulse && b.roarAge() < pulse + Fight::PulseLife;
                assert(q.indices.size() == size_t(waves * 128 * 6));
            }
            crests += waves > previous;
            previous = waves;
            b.advance({});
        }
        assert(crests == Fight::Pulses.size() && widest > std::hypot(aspect, 1.f));
        for (Phase phase : {Phase::Ignite, Phase::Orbit, Phase::Dive, Phase::Exposed, Phase::Results})
        {
            b.phase = phase;
            b.frame = Fight::Roar + 15;
            scene.count = 0;
            scene.cryFront(b, aspect);
            assert(!scene.count && b.roarAge() < 0);
        }
        b.phase = Phase::Ignite;
        b.waveTick = b.tick - 12;
        scene.spinFront(b);
        assert(scene.count == 2);
        auto &front = scene.commands[0];
        assert(!front.refract && front.tint.g == Scene::flameFront.g && front.tint.b == Scene::flameFront.b);
        b.timedRecovery = true;
        b.fx(Effect::Flare, b.bird);
        scene.count = 0;
        scene.effects(b);
        assert(scene.count > 0 && scene.commands[0].tint.g == Scene::flameFront.g);
    }
    // Distinct stereo loops, including the pause path, replay and a switch
    // back to the shared Phoenix bank. Check both channels across a wrap.
    {
        Audio mixer(data);
        mixer.musicGain = 1.f;
        std::array<float, 8> pcm{};
        auto song = std::make_shared<const std::vector<short>>(
            std::initializer_list<short>{2048, -4096, 8192, 1024, 512, -512});
        mixer.setSong(song);
        mixer.mix(pcm.data(), 1, 2);
        mixer.mix(pcm.data()+2, 3, 2, true);
        for (int i=0; i<8; ++i) assert(pcm[i] == (*song)[i%6]/32768.f);
        mixer.suspended = true;
        mixer.mix(pcm.data(), 2, 2);
        assert(!pcm[0] && !pcm[3]);
        mixer.suspended = false;
        mixer.mix(pcm.data(), 1, 2);
        assert(pcm[0] == .25f);
        mixer.reset();
        mixer.mix(pcm.data(), 1, 2);
        assert(pcm[0] == .0625f);
        mixer.setSong(std::make_shared<const std::vector<short>>(2, -1024));
        mixer.mix(pcm.data(), 4, 2);
        assert(pcm[0] == -.03125f && pcm[7] == -.03125f);
        // The Arid Sands opening skips to bar 17 only at stage start.
        constexpr unsigned lead = 306263, cue = lead + 1630080, length = lead + 5301239;
        auto shamar = std::make_shared<std::vector<short>>(2*length, 0);
        (*shamar)[2*(cue+480)] = 2048;
        (*shamar)[2*lead] = -2048;
        mixer.setSong(shamar, 8);
        std::vector<float> block(2*(length-cue+1));
        mixer.mix(block.data(), length-cue+1, 2);
        assert(block[960]==.0625f && block[2*(length-cue)]==-.0625f);
        mixer.setSong({});
        mixer.mix(pcm.data(), 1, 2);
        assert(pcm[0] == data.audio.at("night/intro").front()/32768.f);
    }
    Audio mix(data);
    mix.musicGain = 0;
    mix.play({"bird/roar", 1.12f}, false);
    std::vector<float> samples(48000 * 2 * 3);
    mix.mix(samples.data(), samples.size() / 2, 2);
    double power = 0, reference = 0;
    const auto &start = data.audio.at("bird/start");
    for (size_t i = 0; i < samples.size(); ++i)
    {
        float s = samples[i];
        assert(std::isfinite(s) && std::abs(s) < .892f);
        if (i < 96000)
        {
            float old = .72f * .92f * start.at(i) / 32768;
            power += s * s;
            reference += old * old;
        }
        if (i >= (Fight::IntroTime - Fight::Roar + Fight::RoarLead) * 1600)
            assert(s == 0);
    }
    assert(power > 1.5 * reference);
}

static void checkOpeningCamera()
{
    Fight b;
    Camera camera;
    while (b.phase == Phase::Arrival)
        b.advance({});
    assert(b.phase == Phase::Ignite);
    do
    {
        camera.follow(b);
        // Project the opening hover down to the soles in 720p UI space.
        Vec boots = b.sonic - Y * .94f - camera.eye;
        float half = dot(boots, camera.forward) * std::tan(camera.fov * Pi / 360);
        assert(half > 0 && 360 * (1 - dot(boots, camera.up) / half) < 720 - 137);
        assert(dot(b.sonic - camera.eye, camera.right) < 0);
        b.advance({});
    } while (b.phase == Phase::Ignite);
    Camera chase;
    chase.follow(b);
    assert(b.phase == Phase::Orbit && len(chase.eye - camera.eye) < .25f);
}
static void checkFlightCamera()
{
    Fight b;
    b.sonic = {0, 18, 0};
    b.bird = {0, 25, -52};
    b.enter(Phase::Orbit);
    b.invulnerable = 200; // Isolate steering from feather knockback and impact shake.
    Camera cam;
    auto step = [&](Pad pad) {
        b.advance(pad);
        cam.follow(b);
        assert(cam.eye.y >= 2.2f);
        assert(std::abs(len(cam.forward) - 1) < .0001f);
        assert(dot(cam.forward, unit(b.sonic - cam.eye)) > .88f);
    };
    Pad pad;
    pad.yaw = .09f;
    pad.pitch = -.1f;
    step(pad);
    assert(!b.view.manual && dot(cam.forward, unit(b.bird - cam.eye)) > .98f);
    Vec start = b.sonic;
    // Measure against the original Perfect Dark Gaia stick response.
    Vec initial = unit(b.bird - b.sonic);
    float yaw = std::atan2(-initial.x, -initial.z);
    float pitch = std::atan2(initial.y, len(flat(initial)));
    float turn = 0, tilt = 0;
    for (int i = 0; i < 90; ++i)
    {
        pad.yaw = i < 50 ? .85f : 0;
        pad.pitch = i < 50 ? .2f : 0;
        float x = pad.yaw, y = pad.pitch;
        TitanFlight::stick(x, y);
        turn += (x * (.014f + .043f * std::abs(x)) - turn) * .29f;
        tilt += (y * (.011f + .030f * std::abs(y)) - tilt) * .29f;
        yaw -= turn;
        pitch = std::clamp(pitch + tilt, -1.545f, 1.545f);
        step(pad);
        assert(b.view.manual && len(b.sonic - start) < .0001f);
        assert(std::abs(b.view.yaw - yaw) < .0001f && std::abs(b.view.pitch - pitch) < .0001f);
        if (i >= 12)
            assert(dot(cam.forward, b.view.forward()) > .9999f);
    }
    Vec aim = cam.forward;
    b.enter(Phase::Dive);
    pad.held = Boost;
    for (int i = 0; i < 10; ++i)
    {
        step(pad);
        assert(dot(cam.forward, aim) > .99999f);
    }
    assert(dot(unit(b.sonic - start), aim) > .9999f && len(b.sonic - start) > 4);
    pad = {};
    pad.tap = Recenter;
    for (int i = 0; i < 20; ++i)
    {
        step(pad);
        pad.tap = 0;
    }
    assert(!b.view.manual && b.view.blend == 0);
    assert(dot(cam.forward, unit(b.bird - cam.eye)) > .97f);
    // Look straight up and down near the floor. A steep tilt must
    // neither put the lens under the arena nor reverse the controls.
    b = Fight{};
    b.sonic = {0, 4.5f, 0};
    b.bird = {0, 19, -46};
    b.enter(Phase::Orbit);
    b.invulnerable = 200; // Isolate steering from feather knockback and impact shake.
    for (int i = 0; i < 143; ++i)
    {
        pad.pitch = i < 50 ? 1.f : -1.f;
        step(pad);
        if (i >= 12)
            assert(dot(cam.forward, b.view.forward()) > .9999f);
        if (i == 49)
            assert(cam.forward.y > .999f);
    }
    assert(cam.forward.y < -.999f);
}
static void checkCameraClearance()
{
    // Return across the yaw seam while the bird passes behind the viewer.
    Fight b;
    b.sonic = {0, 18, 0};
    b.enter(Phase::Orbit);
    b.view.yaw = Pi + std::atan2(1.45f, 10.2f);
    Camera cam;
    Vec last{};
    for (int i = 0; i <= 18; ++i)
    {
        b.bird = b.sonic - radial(.025f * (i - 9)) * Fight::Rim;
        b.view.blend = 1 - i / 18.f;
        cam.follow(b);
        Vec bearing = unit(flat(cam.eye - b.sonic));
        if (i)
            assert(dot(bearing, last) > .94f);
        last = bearing;
    }
    for (float height : {4.5f, 18.f, 32.f})
    {
        b = Fight{};
        b.sonic = Y * height;
        b.bird = {0, 23, -52};
        b.enter(Phase::Orbit);
        b.view.blend = 1;
        b.view.pitch = 1.545f;
        cam.follow(b);
        Vec bearing = unit(flat(cam.eye - b.sonic));
        b.damage(100, b.bird);
        while (b.phase == Phase::Fall)
        {
            cam.follow(b);
            assert(cam.eye.y >= 2.2f && len(cam.eye - b.sonic) > 1.75f);
            assert(dot(unit(flat(cam.eye - b.sonic)), bearing) > .999f);
            if (b.frame == Fight::Land)
                assert(len(flat(cam.eye - b.sonic)) > 4.f);
            b.advance({});
        }
    }
}
static void checkFinalGlide()
{
    // Sample both sides of the camera and the rim, where the exit may
    // have to swing back into the arena instead of continuing outwards.
    for (float radius : {0.f, 14.f, 38.f, 49.f, 55.f, 59.f, 63.f, 65.f})
        for (int i = 0; i < 40; ++i)
        {
            Fight b;
            b.round = Fight::Rounds - 1;
            b.normalHit(42); // Three complete open-target strings before the lethal glide.
            b.origin = Y * 22 + Z * radius;
            b.axis = Fight::approach(b.origin, radial(i * Pi / 20), 10, 59);
            b.side = cross(Y, b.axis);
            b.bird = b.slamBird(0);
            b.sonic = b.slamHero(0);
            b.tick = 5000;
            b.phase = Phase::Rush;
            b.frame = Fight::Slam;
            b.charges = 3;
            b.rush();
            Camera camera;
            float coast = 0;
            bool dip = false, lift = false;
            while (b.whiteout() < 1)
            {
                Vec previous = b.sonic;
                b.advance({});
                assert(b.phase == Phase::Down);
                camera.follow(b);
                Vec ray = b.sonic - camera.eye;
                float half = dot(camera.forward, ray) * std::tan(camera.fov * Pi / 360);
                assert(std::abs(dot(ray, camera.right)) < .85f * half * 16 / 9);
                assert(std::abs(dot(ray, camera.up)) < .85f * half);
                Vec delta = b.sonic - previous;
                assert(len(delta) < .45f);
                if (b.frame > 30)
                {
                    assert(len(delta) > .001f);
                    assert(len(b.bird - b.slamBird(Fight::Knockout)) < .001f);
                    dip |= delta.y < -.01f;
                    lift |= dip && delta.y > .01f;
                }
                if (b.whiteout() > 0)
                    coast += len(delta);
            }
            assert(dip && lift && coast > 2.f);
            // The director can cut to Results after any landing. The entrance
            // has a fixed world mark throughout the camera move, even near a
            // wall or above the recessed mosaic.
            b.phase = Phase::Results;
            const Frame mark = camera.victory(b, 0);
            assert(len(flat(mark.p)) < 69);
            for (int tick = 0; tick <= 480; ++tick)
            {
                float time = tick / 60.f;
                const Frame now = camera.victory(b, time);
                assert(len(now.p - mark.p) < .001f && dot(mark.x, now.x) > .999f);
                assert(camera.eye.y > Fight::ground(camera.eye) + .6f);
                assert(dot(camera.forward, flat(b.origin) - camera.eye) > 12);
                assert(std::abs(dot(camera.forward, camera.up)) < .0001f);
                assert(std::abs(dot(camera.forward, camera.right)) < .0001f);
                if (time < 6.8f)
                    continue;
                // Head pivot of the real raised-glove loop should sit left
                // of the time panel and above the rank banner.
                Vec ray = now(Vec{.118f, .895f, .54f} * 1.48f) - camera.eye;
                float halfHeight = dot(ray, camera.forward) * std::tan(camera.fov * Pi / 360);
                assert(halfHeight > 0);
                float x = dot(ray, camera.right) / halfHeight;
                float y = dot(ray, camera.up) / halfHeight;
                assert(x > -1.1f && x < -.28f && y > .01f && y < .56f);
            }
        }
}
int main(int argc, char **argv)
{
    {
        // Keep the full T crossbar and the original pen advance. A slanted
        // neighbour must not introduce a detached mark below the left edge.
        Image source{512,512,std::vector<uint32_t>(512*512,0xffffffffu)};
        const auto atlas=NightNames::compose(source);
        auto pixel=[&](int x,int y) {
            const int shear=10-y/2;
            return atlas.pixels[(NightNames::row(0)+y)*atlas.w+11+shear+x];
        };
        assert(pixel(0,8)==0xffffffffu && pixel(0,30)==0 && pixel(1,30)==0);
        assert(pixel(10,30)==0xffffffffu && pixel(NightNames::T.width,30)==0xffffffffu);
    }
    static_assert(PhoenixRoute::trialFor("GoToNYETF") == 4);
    static_assert(PhoenixRoute::trialFor("GoToPetraBoss") == 8);
    for (unsigned stage : {4u, 8u})
    {
        Fight b;
        b.startTrial(stage);
        assert(b.route()==stage && b.trialSlot()==(stage==4 ? 2 : 3));
        assert(b.cityTrial && b.wizard()==(stage==4));
        if (b.wizard()) {
            for (float sign : {-1.f,1.f}) {
                auto side=b.flightBounds({sign*80,8,0}), edgeZ=b.flightBounds({0,8,sign*80});
                assert(std::abs(side.x*sign-56.75f)<.01f && std::abs(edgeZ.z*sign-57.25f)<.01f);
                auto corner=b.flightBounds({sign*80,40,-80});
                assert(corner.y==32 && std::abs(corner.x*sign-corner.z-99.498f)<.01f);
                auto stable=b.flightBounds(corner);
                assert(std::abs(corner.x-stable.x)+std::abs(corner.z-stable.z)<.001f);
            }
        }
        for(int tick=0; tick<Fight::EnterTime; ++tick) b.advance({});
        assert(b.phase==Phase::Orbit && b.bossHealth()==100 && b.route()==stage);
    }
    for (unsigned stage : {1u, 2u})
    {
        Fight trial;
        trial.startTrial(stage);
        assert(trial.bossHealth() == 100 && !trial.finalRound());
        static_assert(Fight::TrialScale == 2.f && Fight::InsideTicks <= 90);
        float gap = trial.dropHeight(), velocity = 0;
        int cards = 0, impacts = 0;
        for (int i = 0; i < Fight::TrialIntro; ++i)
        {
            if (i > 0 && i <= Fight::DropTime)
            {
                float speed = gap - trial.dropHeight();
                assert(speed > velocity && gap > 0);
                velocity = speed;
                gap = trial.dropHeight();
            }
            if (i >= Fight::DropTime) assert(trial.dropHeight() == 0);
            for (int j = 0; j < trial.soundCount; ++j)
                if (trial.sounds[j].name == (stage == 1 ? "trial/Titan/land" : "trial/BigMother/land"))
                {
                    assert(i == Fight::DropTime);
                    ++impacts;
                }
            if (trial.nameFrame() >= 0) { assert(trial.nameFrame() == cards); ++cards; }
            trial.advance({});
        }
        assert(cards == Fight::NameTime && trial.nameFrame() < 0 && impacts == 1);
        assert(trial.phase == Phase::Orbit && trial.frame == 0);
        using Move = Fight::NightMove;
        assert(trial.nightMove() == (stage == 1 ? Move::Wave : Move::BodySlam));
        auto defend = [](const Fight &f) {
            Pad p;
            const int before = f.trialContact() - f.frame;
            const auto move = f.nightMove();
            if (move == Move::Wave)
            {
                if (before <= 26 && before >= -18) { p.y = -1; p.held = Boost; }
            }
            else if (move == Move::BodySlam)
            {
                if (before <= 42 && before >= -20) { p.y = -1; p.held = Boost; }
            }
            else
            {
                if (before > 28 && len(flat(f.sonic)) > 24) p.y = 1;
                if (before == 7) p.tap = Guard;
            }
            return p;
        };
        // Both waves ignore the parry even when it covers the crossing.
        for (int range : {19,24,29})
        {
            auto still = trial;
            still.sonic = Z*float(range) + Y*17;
            int end = still.moveLength();
            for (int i=0;i<end;++i)
            {
                Pad p;
                if (i == trial.trialContact()+1) p.tap=Guard;
                if (still.tick>=still.waveAt && still.tick-still.waveAt==5)
                    assert(still.parry && still.health==100);
                still.advance(p);
                assert(!still.vulnerable());
            }
            assert(still.health == 40 && still.waveHit && !still.guards);
            assert(std::abs(len(flat(still.sonic))-Fight::NightRim)<.001f);
        }
        if (stage==1)
        {
            // All three mallet contacts are necessary and still leave
            // one counter to land. Success must span move boundaries.
            for (int mask=0;mask<8;++mask)
            {
                auto t=trial;
                t.strikes=1;
                do t.scheduleNight(); while(t.nightMove()!=Move::Triple);
                t.sonic=Z*24+Y*17;
                for (int i=0;i<370 && t.strikes==1;++i)
                {
                    auto pad=defend(t);
                    if (!(mask & (1<<t.dives))) pad.tap=0;
                    t.advance(pad);
                    assert(!t.vulnerable());
                }
                if (mask==7) assert(t.guards==3 && t.health==100);
                else assert(t.guards<3 && t.health<100);
            }
            auto spin=trial;
            spin.strikes=1;
            do spin.scheduleNight(); while(spin.nightMove()!=Move::Spin);
            spin.sonic=Z*23+Y*17;
            for (int i=0; i<185 && spin.strikes==1; ++i) spin.advance(defend(spin));
            assert(spin.strikes==2 && spin.health==100 && !spin.vulnerable() && spin.guards==1);

            // The third mallet hit follows a late lateral move and breaks the two-parry streak.
            auto evade=trial;
            evade.strikes=1;
            do evade.scheduleNight(); while(evade.nightMove()!=Move::Triple);
            evade.sonic=Z*24+Y*17;
            for (int i=0; i<350 && evade.strikes==1 && !evade.vulnerable(); ++i)
            {
                auto input=defend(evade);
                if (evade.dives==2)
                {
                    input.tap=0;
                    if (evade.frame==evade.clubHit(2)-2)
                        evade.sonic={24,17,0};
                }
                evade.advance(input);
            }
            assert(evade.strikes==2 && !evade.vulnerable() && evade.health==75 && !evade.guards);
        }
        else
        {
            for (int round=0; round<3; ++round)
            {
                auto pattern=trial;
                pattern.round=round;
                for (int i=0; i<3; ++i)
                {
                    pattern.strikes=i+1;
                    assert(pattern.nightMove()==Move::Stretch);
                    assert(pattern.leftPunch()==((i+round)%2==1));
                }
            }
            auto miss=trial;
            miss.strikes=4;
            miss.scheduleNight();
            assert(miss.nightMove()==Move::Sweep);
            for (int j=0;j<=miss.trialContact();++j) miss.advance({});
            assert(!miss.vulnerable() && miss.health==75);
        }
        int punches=0;
        for (int i=0;i<1400 && !trial.vulnerable();++i)
        {
            if (trial.frame==0 && trial.nightMove()==Move::Stretch)
                assert(trial.leftPunch()==(punches++==1));
            trial.advance(defend(trial));
        }
        assert(trial.vulnerable() && trial.health==100);
        assert(trial.guards==4);
        if (stage==2) assert(punches==3 && trial.nightMove()==Move::Sweep);
        auto timeout = trial;
        for (int i = 0; i < Fight::BurnoutTicks + 4; ++i) timeout.advance({});
        assert(timeout.phase == Phase::Orbit && !timeout.strikes && !timeout.guards);

        int hidden = 0, touchdown = 0, apex = 0, recoveries = 0, slams = 0;
        float peak = 0;
        for (int i = 0; i < 5500 && trial.phase != Phase::Results; ++i)
        {
            Pad pad;
            if (trial.phase == Phase::Orbit)
                pad = defend(trial);
            if (trial.vulnerable())
                assert(trial.guards==4 && (stage==1 || trial.nightMove()==Move::Sweep));
            assert(trial.health==100);
            if (trial.vulnerable())
            {
                if (!trial.close()) pad.y = 1.f;
                else if (trial.pose < 0 && trial.charges == 3) pad.tap = Triangle;
                else if (trial.pose < 0 || trial.pose == 9) pad.tap = Cross;
                else if (trial.pose == 22) pad.tap = Circle;
            }
            float hp = trial.bossHealth();
            int hits = trial.passHits;
            int round = trial.round;
            const auto phase = trial.phase;
            trial.advance(pad);
            assert(trial.bossHealth() <= hp + .001f);
            if (trial.round != round)
            {
                assert(trial.round == round+1 && trial.phase == Phase::Orbit && !trial.charges && !trial.passHits);
                assert(std::abs(trial.bossHealth()-100.f*(2-round)/3)<.001f);
                ++recoveries;
            }
            if (phase == Phase::Rush && trial.phase == Phase::Down) ++slams;
            if (!trial.finishTime) assert(trial.bossHealth() > 0);
            if (trial.passHits > hits) assert(trial.bossHealth() < hp);
            if (trial.inside()) ++hidden;
            const bool landing = stage == 2 && (trial.phase == Phase::Down || trial.phase == Phase::Results);
            assert(std::isfinite(len(trial.sonic)) && trial.sonic.y >= (landing ? Fight::BraceHeight : .45f));
            if (trial.phase == Phase::Rush)
            {
                assert(!trial.finishTime && !trial.whiteout());
                assert(trial.inside() == (stage == 2 && trial.frame >= Fight::BellyEntry));
                if (stage == 2 && trial.frame == Fight::BellyEntry)
                {
                    assert(Fight::Dash <= 4);
                    assert(len(trial.breakPos(trial.frame-Fight::Dash)-trial.sonic)>11);
                }
                if (stage == 1 && trial.frame > Fight::TitanBlows.back())
                {
                    Vec delta = trial.sonic-trial.throwPos(trial.frame-1);
                    // The fist and torso describe one accelerating curve. The
                    // shoulder carries sideways momentum before straightening.
                    int frame = trial.frame;
                    Vec center = trial.titanCenter(Fight::titanTime(float(frame)));
                    Vec prev = trial.titanCenter(Fight::titanTime(float(frame-1)));
                    assert(len(delta - (center-prev)) < .0001f);
                    assert(len(flat(delta)) < .62f && delta.y < 0);
                    if (frame == Fight::TitanBlows.back()+5)
                        assert(len(flat(center-trial.titanCenter(155)))>1.9f);
                    if (frame > Fight::TitanBlows.back()+1)
                        assert(delta.y < prev.y-trial.titanCenter(Fight::titanTime(float(frame-2))).y);
                }
                if (stage == 1 && trial.passHits > hits)
                {
                    constexpr int keys[] = {36,78,155};
                    assert(std::abs(Fight::titanTime(float(trial.frame))-keys[hits]) < .001f);
                }
                peak = std::max(peak,trial.flareUp());
            }
            if (trial.phase == Phase::Down)
            {
                assert(bool(trial.finishTime) == trial.finalRound());
                assert(trial.passHits == (stage == 1 ? 3 : Fight::Passes) && !trial.inside());
                if (!trial.finalRound()) assert(!trial.whiteout());
                if (stage == 1) assert(Fight::GroundSlam == 78 && Fight::TitanBlows.back() == 66);
                if (stage == 2)
                {
                    if (trial.frame == Fight::Crest)
                    {
                        ++apex;
                        assert(trial.sonic.y == Fight::ArcHeight && trial.sonic.y > 80);
                        // One arc with continuous forward speed and exactly one crest.
                        for (int j=1;j<Fight::Touchdown;++j)
                        {
                            Vec a=trial.nightExit(j)-trial.nightExit(j-1);
                            Vec b=trial.nightExit(j+1)-trial.nightExit(j);
                            assert(dot(a,trial.axis)>0 && dot(b,trial.axis)>0);
                            assert((j<=Fight::Crest)==(a.y>0));
                            assert(len(a)>.65f && dot(unit(a),unit(b))>.94f);
                        }
                    }
                    if (trial.frame > Fight::Crest && trial.frame <= Fight::Touchdown)
                        assert(trial.sonic.y < trial.nightExit(trial.frame-1).y);
                    if (trial.frame == Fight::Touchdown && !trial.contactStop) {
                        ++touchdown;
                        assert(trial.nightExit(trial.frame-1).y > 3.5f);
                        assert(std::abs(trial.sonic.y - Fight::BraceHeight) < .001f);
                        assert(std::abs(len(flat(trial.sonic))-Fight::OuterLanding) < .001f);
                        ArenaCollision ice;
                        Vec at = trial.axis * Fight::OuterLanding;
                        ice.add(at+Vec{-2,4,-2},at+Vec{0,4,2},at+Vec{2,4,-2});
                        auto blocked = trial;
                        blocked.chooseBrace(&ice);
                        assert(blocked.braceRadius < Fight::OuterLanding);
                        assert(ice.surfaceTop(blocked.nightExit(Fight::Touchdown),1.15f,12.f)<.05f);
                        blocked.chooseBrace(nullptr);
                        assert(blocked.braceRadius == Fight::OuterLanding);
                    }
                    if (trial.frame <= 64 + Fight::MotherHold) assert(!trial.whiteout());
                    if (trial.frame > 164) assert(trial.sonic.y > 6);
                }
            }
        }
        assert(trial.phase == Phase::Results && trial.finishTime && trial.bossHealth() == 0);
        assert(trial.charges == 3 && trial.passHits == (stage == 1 ? 3 : Fight::Passes));
        assert(recoveries == 2 && slams == 3 && trial.round == 2 && trial.finalRound());
        assert(stage == 1 ? !hidden && !peak : hidden == 3*(Fight::Breakout-Fight::BellyEntry) &&
               peak > .98f && apex == 3 && touchdown == 3);
        assert(trial.whiteout() == 1.f);
    }
    // A lethal hit keeps the gameplay camera, including a side view
    // during a dive, with no added zoom, orbit or shake at impact.
    for (auto from : {Phase::Dive, Phase::Orbit})
    {
        Fight b;
        b.sonic = {0, 19, 12};
        b.bird = {0, 24, -28};
        b.enter(from);
        b.frame = b.diveTime() - 1;
        Camera cam;
        cam.follow(b);
        Vec arm = cam.eye - b.sonic, aim = cam.forward;
        float lens = cam.fov;
        b.damage(100, b.bird);
        while (b.phase == Phase::Fall)
        {
            cam.follow(b);
            assert(cam.fov == lens);
            assert(len(flat(cam.eye - b.sonic - arm)) < .0001f);
            if (b.sonic.y + arm.y >= 2.2f)
                assert(dot(aim, cam.forward) > .9999f);
            assert(dot(cam.forward, unit(b.sonic - cam.eye)) > .88f);
            b.advance({});
        }
    }
    checkNightFloor();
    checkResultMusic();
    checkGaugeName();
    constexpr int cutoff[] = {12000, 15000, 18000, 21000, 27000};
    for (unsigned i = 0; i < 5; ++i)
    {
        assert(PhoenixRoute::timeRank((cutoff[i] - 1) / 100.f) == i);
        assert(PhoenixRoute::timeRank(cutoff[i] / 100.f) == i);
        assert(PhoenixRoute::timeRank((cutoff[i] + 1) / 100.f) == i + 1);
    }
    assert(PhoenixRoute::timeRank(5176.f / 60.f) == 0);
    assert(PhoenixRoute::timeRank(601.f) == 5);
    checkTimeRow();
    checkFinalGlide();
    checkCameraClearance();
    checkOpeningCamera();
    checkFlightCamera();
    checkTurn(0);
    checkTurn(1);
    using namespace PhoenixRoute;
    std::string shortInput =
        "<China><day><day1>GoToChinaAction</day1></day><GroupId>M_China_B1</GroupId></China>";
    auto clean = shortInput;
    prepare("StageList.xml", shortInput.data(), shortInput.size());
    assert(!catalogReady && shortInput == clean);
    std::string stage =
        "<China><day><day1>" + std::string(520, ' ') +
        "<SeqId>GoToChinaAction</SeqId></day1></day><night><GroupId>M_China_B1</GroupId></night></China>";
    prepare("StageList.xml", stage.data(), stage.size());
    assert(catalogReady && stage.find("<dayBoss>") < stage.find("</day>"));
    std::string launch = "SR_Usual_ChinaNightBoss" + std::string(600, ' ');
    prepare("GoToChinaBoss.seq.xml", launch.data(), launch.size());
    assert(sequenceReady && launch.find("SR_EnterChinaNightBoss") != launch.npos);
    assert(launch.find("SR_EnterEggManLandBoss") == launch.npos);
    assert(launch.find("AutoSave") == launch.npos);
    if (argc != 4)
        return 0;
    // Optional private-data checks. Use the two extracted XML files and a directory for outputs.
    catalogReady = sequenceReady = false;
    std::filesystem::path root = argv[1], app = argv[2], out = argv[3];
    for (auto file : {"StageList.xml", "GoToChinaBoss.seq.xml"})
    {
        std::ifstream in(app / file, std::ios::binary);
        std::string xml((std::istreambuf_iterator<char>(in)), {});
        assert(in && xml.size() > 500);
        prepare(file, xml.data(), xml.size());
        std::ofstream(out / file, std::ios::binary) << xml;
    }
    assert(available(root));
    std::ifstream profile(app.parent_path() / "#BossFinalDarkGaia" / "SceneEffect.prm.xml",
                          std::ios::binary);
    std::string effects((std::istreambuf_iterator<char>(profile)), {});
    assert(effects.size() > 8000);
    auto original = effects;
    selected = false;
    prepare("SceneEffect.prm.xml", effects.data(), effects.size());
    assert(effects == original);
    selected = true;
    prepare("SceneEffect.prm.xml", effects.data(), effects.size());
    assert(effects != original);
    assert(effects.find("<ms_FocusNearFarRange.z>200</ms_FocusNearFarRange.z>") != effects.npos);
    assert(effects.find("<ms_BloomScale>0.1</ms_BloomScale>") != effects.npos);
    std::ofstream(out / "SceneEffect.prm.xml", std::ios::binary) << effects;
    Data data(root / "SoloGaia" / "Phoenix.bin");
    checkOpening(data);
    {
        Scene scene(data);
        // The Phoenix name uses two animated fire groups around three
        // metallic word cells from the original night boss title scene.
        scene.title(-1, 16.f / 9);
        scene.title(Fight::NameTime, 16.f / 9);
        assert(scene.count == 0);
        scene.title(35, 16.f / 9);
        assert(scene.count == 3);
        for (size_t i = 0; i < scene.count; ++i)
        {
            auto &batch = scene.commands[i];
            assert(batch.card && !batch.source);
            assert(batch.texture == (i == 1 ? "mat_boss_en_001" : "mat_result_comon_001"));
            assert(batch.mode == (i == 1 ? Mode::Alpha : Mode::Glow));
            for (auto index : batch.indices)
                assert(index < batch.vertices.size());
        }
        scene.count = 0;
        scene.title(100, 16.f / 9);
        auto &title = scene.commands.front();
        assert(scene.count == 1 && title.vertices.size() == 12);
        assert(std::abs(title.vertices[0].v - 240.f / 512) < .0001f);
        assert(std::abs(title.vertices[8].v - 280.f / 512) < .0001f);
        float width = title.vertices[2].p.x - title.vertices[0].p.x;
        scene.count = 0;
        scene.title(100, 32.f / 9);
        assert(std::abs(2 * (title.vertices[2].p.x - title.vertices[0].p.x) - width) < .0001f);
        scene.count = 0;
        // Both titles keep the original 180 samples. The cast texture
        // contains a single row for Titan and two rows for Big Mother.
        const auto &letters = data.textures.at("mat_trial_names");
        assert(letters.w == NightNames::Width && letters.h == NightNames::Height);
        for (bool city : {false,true})
        for (unsigned stage : {1u,2u})
        {
            for (float aspect : {4.f/3, 16.f/9, 2496.f/1152, 32.f/9})
            {
                for (int t=0; t<Fight::NameTime; ++t)
                {
                    scene.count = 0;
                    scene.title(t,aspect,stage,city);
                    int words = 0;
                    for (size_t i=0; i<scene.count; ++i)
                    {
                        const auto &draw = scene.commands[i];
                        assert(draw.card && !draw.source);
                        if (draw.mode != Mode::Alpha) continue;
                        assert(draw.texture == (city ? "mat_city_names" : "mat_trial_names"));
                        words += int(draw.vertices.size()/4);
                        for (const auto &v : draw.vertices)
                        {
                            assert(v.u >= 0 && v.u <= 1 && v.v > 0 && v.v < 1);
                            if (t == 100) assert(std::abs(v.p.x) <= 1 && std::abs(v.p.y) <= 1);
                        }
                    }
                    if (t == 100) assert(words == int(stage));
                }
            }
        }
        scene.count = 0;
        scene.camera.aim({-4,1,15},{0,.6f,10},38);
        scene.snowImpact({0,0,10},9);
        assert(scene.count == 3 && scene.commands[2].vertices.size() > 100);
        scene.count = 0;
        scene.snowImpact({},56);
        assert(!scene.count);
        // The pad touches the face, the edge and the vertex of a triangle.
        auto &surface = scene.batch("", Mode::Solid, {});
        assert(!surface.card);
        surface.vertices = {{{0, 0, 0}, 0, 0}, {{2, 0, 0}, 0, 0}, {{0, 0, 2}, 0, 0}};
        surface.indices = {0, 1, 2};
        assert(std::abs(scene.handOffset(0, {.4f, .2f, .4f}) - .05f) < .0001f);
        assert(std::abs(scene.handOffset(0, {1, 0, -.15f}) - .2f) < .0001f);
        assert(std::abs(scene.handOffset(0, {-.09f, 0, -.12f}) - .2f) < .0001f);
        assert(scene.handOffset(0, {-1, 0, 0}) == 0);
        assert(Fight::ground({7.81f, 0, 0}) == .14f);
        assert(Fight::ground({13, 0, 0}) > -.85f && Fight::ground({13, 0, 0}) < -.8f);
        assert(Fight::ground({42, 0, 25}) > 0 && Fight::ground({-41, 0, 27}) > 0);
        scene.count = 0;
        scene.contactShadow({8, 0, 0}, {6, 0, 0}, {0, 0, 4}, 1);
        for (auto &v : scene.commands[0].vertices)
            assert(v.p.y > Fight::ground(v.p) && v.p.y < Fight::ground(v.p) + .02f);
        scene.camera.aim({0, 4, 20}, {0, 4, 0}, 53);
        // Dark Gaia draws the aura and successful parry. Guarding and combo
        // progress must never add Phoenix timing rings or flash cards.
        Fight b;
        auto checkAura = [&] {
            scene.count = 0;
            scene.player(b);
            scene.effects(b);
            assert(scene.count == 0);
        };
        b.enter(Phase::Bank);
        while (b.phase == Phase::Bank || b.phase == Phase::Dive)
        {
            checkAura();
            Pad p{};
            if (b.untilDive() == 9)
                p.tap = Guard;
            b.advance(p);
        }
        assert(b.guards == 1 && b.effectIndex == 1 && b.effects[0].type == Effect::Parry);
        checkAura();
        b = Fight{};
        b.enter(Phase::Exposed);
        for (b.charges = 0; b.charges <= 3; ++b.charges)
            checkAura();
        scene.count = 0;
        scene.arc({0, 2, 0}, {5, 5, 0}, .056f, .9f, 7);
        const auto &arc = scene.commands.front();
        assert(arc.texture == "eff_com_thunder_00" && arc.tint.r > arc.tint.g && arc.tint.g > arc.tint.b);
        assert(arc.indices.size() >= 24 && arc.indices.size() % 3 == 0);
        for (auto index : arc.indices)
            assert(index < arc.vertices.size());
        for (size_t i = 0; i < arc.vertices.size(); i += 2)
            assert(len(arc.vertices[i].p - arc.vertices[i + 1].p) < .125f);
    }
    {
        assert(data.support.size() == 10494 && data.audio.contains("bird/towerbreak"));
        for (Vec p : {Vec{}, Vec{3.59f, 0, .39f}, Vec{-5.23f, 0, .07f}, Vec{14, 0, 0}, Vec{18, 0, 0},
                      Vec{48, 0, 0}})
        {
            Fight b;
            b.target = p;
            b.findLanding(data.arena);
            assert(b.target.y >= data.arena.surfaceTop(b.target, 1.12f) - .0001f);
            assert(b.target.y < .16f && b.target.y > -.9f);
            assert(len(flat(b.target - p)) < 6.01f);
        }
        Fight broken;
        Scene city(data);
        city.buildings(broken);
        size_t whole = city.count;
        assert(whole == 12);
        broken.breakTick = 0;
        broken.tick = 65;
        city.count = 0;
        city.buildings(broken);
        assert(city.count > 100);
        for (size_t i = 0; i < data.towers.size(); ++i)
        {
            Vec p = data.arena.towers[i];
            assert(broken.towerAge(p) > 0);
            assert(data.arena.contact(p - Z * 23, p + Z * 23) < 1);
            assert(data.arena.contact(p - Z * 23, p + Z * 23, false) > 1);
            assert(data.towers[i].pieces.size() == 15);
        }
        broken.tick = 200;
        city.count = 0;
        city.buildings(broken);
        assert(city.count == 18);
        city.count = 0;
        city.buildings(Fight{});
        assert(city.count == whole);
        assert(data.arena.contact({0, 4, 0}, {0, -1, 0}) < 1);
        assert(data.arena.contact({0, 20, 0}, {0, 20, 56}) > 1);
        assert(data.meshes.at("flat_feather").size() == 2 && data.meshes.at("feather").size() == 2);
        Fight b;
        b.round = Fight::Rounds - 1;
        b.enter(Phase::Ignite);
        Scene scene(data);
        int blasts = 0, shots = 0, both = 0;
        bool sawSheet = false;
        while (b.phase != Phase::Dive)
        {
            Pad pad{};
            pad.held = Boost;
            pad.x = 1;
            b.advance(pad, &data.arena);
            bool flat = false, spin = false;
            for (auto &f : b.feathers)
                if (f.age >= 0)
                {
                    shots += f.age == 0;
                    flat |= f.flatVane();
                    spin |= !f.flatVane();
                }
            both += int(flat && spin);
            for (auto &fx : b.effects)
                blasts += int(fx.type == Effect::Detonate && fx.tick == b.tick);
            scene.count = 0;
            scene.camera.follow(b);
            scene.effects(b);
            int models = 0;
            for (size_t i = 0; i < scene.count; ++i)
            {
                auto &q = scene.commands[i];
                models += q.source != nullptr;
                sawSheet |= q.texture == "eff_common_explosion1";
                for (auto j : q.indices)
                    assert(j < q.vertices.size());
                for (auto &v : q.vertices)
                    assert(std::isfinite(v.p.x) && std::isfinite(v.p.y) && std::isfinite(v.p.z));
            }
            assert(models == 2 * (int(flat) + int(spin)));
        }
        assert(both > 100 && shots == 60 && blasts == shots && sawSheet);
    }
    Audio audio(data);
    for (auto &[name, clip] : data.audio)
    {
        assert(name.find("WHG") == std::string::npos);
        assert(!clip.empty() && clip.size() % 2 == 0);
        assert(*std::max_element(clip.begin(), clip.end()) > 100);
    }
    for (auto key : {"hurt1","hurt2"})
        for (bool ja : {true,false})
            assert(!TitanMix::selectCue(data.audio,key,ja).samples);
    for (auto key : {"kick1", "kick2", "punch1", "punch2", "triangle", "triangle_growl"})
    {
        auto e = TitanMix::selectCue(data.audio, key, false),
             j = TitanMix::selectCue(data.audio, key, true);
        assert(e.samples && j.samples && e.voice && j.voice && e.samples != j.samples);
    }
    for (auto key : {"bird/start", "bird/attack", "bird/damage1", "bird/damage2", "bird/breath",
                     "bird/dead2", "bird/storm1", "bird/explode"})
        assert(data.audio.contains(key));
    audio.musicGain = .5f;
    assert(data.audio.at("triangle") != data.audio.at("triangle_growl"));
    assert(data.audio.at("ja/triangle") != data.audio.at("ja/triangle_growl"));
    const auto &intro = data.audio.at("night/intro");
    const auto &loop = data.audio.at("night/loop");
    std::vector<float> stream(intro.size() + loop.size() + 4800);
    audio.mix(stream.data(), stream.size() / 2, 2);
    for (size_t i = 0; i < 4800; ++i)
        assert(stream[intro.size() + i] == stream[intro.size() + loop.size() + i]);
    assert(stream[0] == intro[0] * .5f / 32768.f);
    // A second mix of the same track should reach silence at full white
    // without a gain step, then return at normal volume on a retry.
    audio.reset();
    Fight ending;
    ending.phase = Phase::Down;
    ending.round = Fight::Rounds - 1;
    ending.finishTime = 1;
    float last = 1;
    std::array<float, 1600> block{};
    for (int i = 0; i < Fight::Knockout; ++i)
    {
        ending.frame = i;
        const float target = 1 - ending.whiteout();
        assert(target <= last && target >= 0);
        audio.whiteout = ending.whiteout();
        audio.mix(block.data(), 800, 2);
        for (int j = 0; j < 1600; ++j)
        {
            float gain = std::lerp(last, target, (j / 2 + 1) / 800.f);
            assert(std::abs(block[j] - gain * stream[1600 * i + j]) < .00001f);
        }
        last = target;
    }
    assert(last == 0);
    for (float sample : block)
        assert(sample == 0);
    std::vector<float> results(7500 * 6, .5f);
    for (int i = 0; i < 7500; i += 250)
        audio.fadeInResults(results.data() + 6 * i, 250, 6);
    assert(results[0] == 0 && results.back() == .5f);
    for (size_t i = 1; i < results.size(); ++i)
    {
        assert(results[i] >= results[i - 1] && results[i] - results[i - 1] < .0002f);
        assert(results[i] == results[i - i % 6]);
    }
    audio.reset();
    audio.mix(block.data(), 800, 2);
    assert(std::equal(block.begin(), block.end(), stream.begin()));
    std::fill(block.begin(), block.end(), 0.f);
    audio.mix(block.data(), 800, 2, true);
    assert(std::equal(block.begin(), block.end(), stream.begin() + 1600));
    audio.mix(block.data(), 800, 2);
    assert(std::equal(block.begin(), block.end(), stream.begin() + 3200));
    audio.suspended = true;
    audio.mix(stream.data(), 1000, 2);
    for (int i = 0; i < 2000; ++i)
        assert(stream[i] == 0.f);
    for (auto &[_, tx] : data.textures)
        assert(((4 * tx.w + 255) & ~255u) * tx.h <= 16u * 1024 * 1024);
    assert(!data.meshes.contains("sonic") && !data.textures.contains("glyph"));
    assert(data.textures.contains("mat_boss_en_001"));
    assert(data.torches.size() == 6);
    assert(!data.textures.contains("chn_obj_ly_potblackA_dif"));
    // Check both animation grids throughout their cycles, including the
    // transition back to the first frame. No quad may span two cells.
    {
        Scene scene(data);
        scene.camera.aim({0, 8, 0}, {0, 4, -1}, 45);
        for (int frame = 0; frame < 100; ++frame)
        {
            scene.count = 0;
            scene.torches(float(frame));
            assert(scene.count == data.torches.size() * 4);
            for (size_t i = 0; i < scene.count; ++i)
            {
                const auto &q = scene.commands[i];
                const int grid = q.texture == "eff_comon_fire01" ? 4 : 2;
                assert(q.mode == Mode::Glow && q.vertices.size() == 4);
                assert(data.textures.contains(q.texture));
                for (const auto &v : q.vertices)
                {
                    assert(v.u > 0 && v.u < 1 && v.v > 0 && v.v < 1);
                    assert(int(v.u * grid) == int(q.vertices.front().u * grid));
                    assert(int(v.v * grid) == int(q.vertices.front().v * grid));
                }
            }
        }
    }
    for (auto key : {"chnboss_etc_hh_lantern01_lmi", "chnboss_builparts_hh_door03_lmi",
                     "chn_builparts_st_window03_lmi"})
    {
        assert(data.textures.contains(key));
        const auto &floor = data.meshes.at("arena");
        assert(std::any_of(floor.begin(), floor.end(), [&](const Part &p) { return p.emission == key; }));
    }
    std::set<int> glare;
    for (auto &p : data.meshes.at("lit"))
        glare.insert(materialPass(3, p.texture));
    for (int surface : {11, 12, 13, 18, 19})
        assert(glare.contains(surface));
    // Sample the middle of each former stand in the courtyard light map.
    const auto &floor = data.textures.at("gia-13_a0000");
    assert(floor.w == 512 && floor.h == 512);
    for (int offset : {174 * 512 + 124, 167 * 512 + 401, 406 * 512 + 261})
        assert(((floor.pixels.at(offset) >> 8) & 255u) >= 75);
    size_t baked = 0, normals = 0, emissive = 0;
    // Keep the Holoska sea off the Phoenix pond and Apotos terrain paths.
    assert(materialPass(2, "ho/snw_water_st_night_dif") == 23);
    assert(materialPass(2, "ap/myk_water_yr_sea01_dif") == 2);
    assert(materialPass(2, "myk_water_st_common_dif") == 8);
    unsigned water = 0, flowers = 0, pots = 0, falls = 0, mist = 0;
    std::set<int> eyes;
    assert(data.textures.contains("eff_supersonic_forceaura02"));
    for (auto &[name, parts] : data.meshes)
        for (auto &p : parts)
        {
            if (name == "arena")
            {
                switch (materialPass(2, p.texture))
                {
                case 8:
                    assert(p.slot == 1 && p.lightmap == "sea_env" &&
                           p.normal == "nyc_water_st_basic1_nrm" &&
                           p.emission == "myk_water_st_basic2_nrm");
                    for (auto &v : p.vertices)
                    {
                        assert(v.position.y > .03f && v.position.y < .04f);
                        assert(std::abs(v.lightV) > .01f);
                    }
                    water += p.vertices.size();
                    break;
                case 9:
                    assert(p.slot == 1 && !p.normal.empty() && std::abs(p.vertices.front().lightV) > .5f);
                    ++falls;
                    break;
                case 10:
                    assert(p.slot == 1 && std::abs(p.vertices.front().lightV) > .01f);
                    ++mist;
                    break;
                case 14:
                    assert(p.slot == 2);
                    flowers += p.vertices.size();
                    break;
                case 15:
                    pots += p.vertices.size();
                    break;
                }
                if (!p.lightmap.empty())
                    ++baked;
                for (const auto &v : p.vertices)
                    for (Vec center :
                         {Vec{42.55f, 0, 25.6f}, Vec{-41.25f, 0, 27.7f}, Vec{1.35f, 0, -49.48f}})
                        if (len(flat(v.position - center)) < 10.f)
                            assert(v.position.y < 2.f);
            }
            if (!p.normal.empty())
                ++normals;
            if (!p.emission.empty())
                ++emissive;
            if (name == "bird" || name == "lit")
            {
                eyes.insert(materialPass(3, p.texture));
                for (auto &v : p.vertices)
                    for (int j = 0; j < 4; j++)
                        if (v.weights[j])
                            assert(v.joints[j] < 218);
            }
        }
    assert(baked > 300 && normals > 5 && emissive >= 3);
    assert(water == 89 && flowers == 1812 && pots == 0 && falls == 3 && mist);
    for (int pass : {11, 12, 13})
        assert(eyes.contains(pass));
    std::cout << baked << " baked batches, " << normals << " normal-mapped, " << emissive << " emissive.\n";
    std::cout << "Phoenix stage route and " << data.audio.size()
              << " audio clips checked. Night music intro " << intro.size() / 96000. << " s and loop "
              << loop.size() / 96000. << " s.\n";
}
