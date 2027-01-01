#ifdef NDEBUG
#undef NDEBUG
#endif
#include "phoenix_battle.h"
#include "titan_mix.h"
#include <cassert>
#include <cmath>
using namespace Phoenix;
using SuperImpact::Weight;

static void contacts(unsigned route, bool close)
{
    Fight f;
    f.startTrial(route);
    f.enter(Phase::Collapse);
    if (f.cityTrial) f.cityBegin(Fight::Move::Dizzy);
    f.sonic = f.bird + Vec{0, 0, close ? 8.f : 160.f};
    int count = 0;
    for (int t = 0; t <= 90; ++t)
    {
        f.soundCount = 0;
        ++f.tick;
        Pad p{};
        p.held = p.tap = t == 0 || t == 8 ? Cross : t == 13 ? Circle : 0;
        const float hp = f.bossHealth();
        f.combo(p);
        int sounds = 0;
        for (int i = 0; i < f.soundCount; ++i)
            if (f.sounds[i].name.starts_with("super/"))
            {
                assert(f.sounds[i].name == (count < 2 ? "super/jab" : "super/kick"));
                ++sounds;
            }
        const bool landed = f.bossHealth() < hp;
        assert(sounds == int(landed));
        assert((f.contactPulse.tick == f.tick) == landed);
        if (landed)
        {
            assert(f.contactPulse.weight == (count < 2 ? Weight::Jab : Weight::Kick));
            ++count;
        }
    }
    assert(count == (close ? 4 : 0));
}

static void camera()
{
    for (Weight k : {Weight::Jab, Weight::Kick, Weight::Flurry, Weight::Pass, Weight::Heavy, Weight::Finish})
    {
        SuperImpact::Pulse p{10,k,-1}, mirror{10,k,1};
        float peak = 0.f;
        for (int t=0; t<45; ++t)
        {
            auto s = p.offset(t, 1.f), m = mirror.offset(t, 1.f);
            auto wide = p.offset(t, 2.15f);
            assert(std::abs(s.x - wide.x * 2.15f) < 1.e-6f && s.y == wide.y);
            assert(s.x == -m.x && s.y == m.y);
            float pixels = std::hypot(s.x, s.y) * 360.f;
            if (t < 10 || t >= 28) assert(pixels == 0.f);
            if (t == 10) peak = pixels;
            assert(pixels <= peak && peak <= 26.01f);
        }
        assert(peak > 6.f);
        if (k==Weight::Finish) assert(peak > 25.f);
    }
}

static void audio()
{
    TitanMix::Bank bank;
    for (auto key : {"impactS","impactL","impactXL","slam"})
        bank[key] = std::vector<short>(48000, 9000);
    const auto original = bank;
    SuperImpact::prepare(bank);
    for (auto &[key, sample] : original) assert(bank.at(key)==sample);
    const auto prepared = bank;
    SuperImpact::prepare(bank);
    assert(prepared == bank);
    for (auto key : {"super/jab","super/kick","super/heavy","super/slam"})
    {
        const auto &cue = bank.at(key);
        assert(cue.front()==0 && cue[1]==0 && cue[480] > 15000 && cue.back() <= 9000);
        assert(!TitanMix::selectCue(bank, key, true).voice);
        for (unsigned channels : {2u,6u})
        {
            TitanMix::Bus bus;
            for (int i=0;i<6;i++) bus.trigger(cue, .7f, 0.f, false);
            std::vector<float> mix(4096*channels);
            bus.mix(mix.data(), 512, channels, 0.f);
            for (float v : mix) assert(v == 0.f);
            bus.mix(mix.data(), 4096, channels, 1.f);
            float peak = 0;
            for (float v : mix) peak = std::max(peak,std::abs(v));
            assert(peak > .8f && peak <= .89126f);
        }
    }
    TitanMix::Bank old;
    old["impactS"] = {1,2,3,4};
    SuperImpact::prepare(old);
    assert(old.at("super/jab") == old.at("impactS"));
}

int main()
{
    for (auto route : {0u,1u,2u,4u,8u}) { contacts(route,true); contacts(route,false); }
    camera();
    audio();
}
