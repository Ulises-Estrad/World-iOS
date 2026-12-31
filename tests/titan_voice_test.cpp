#include "titan_voice.h"
#include "titan_mix.h"
#include <cassert>

int main()
{
    using namespace TitanMix;
    static_assert(std::string_view(triangleTake(0))=="triangle");
    static_assert(std::string_view(triangleTake(1))=="triangle_growl");
    static_assert(std::string_view(triangleTake(2))=="triangle");
    Bank bank;
    for (const std::string key : {"punch1", "punch2", "kick1", "kick2",
                                  "triangle", "triangle_growl"})
    {
        const short id = static_cast<short>(bank.size()+1);
        bank[key] = {id, id};
        const auto fallback = selectCue(bank, key, true);
        assert(fallback.voice && fallback.samples == &bank.at(key));
        bank["ja/"+key] = {};
        assert(selectCue(bank, key, true).samples == &bank.at(key));
        bank["ja/"+key] = {short(-id), short(-id)};
        // Switching language must work without a bank reload.
        for (bool japanese : {false, true, false})
        {
            const auto cue = selectCue(bank, key, japanese);
            assert(cue.voice && cue.samples == &bank.at(japanese ? "ja/"+key : key));
            Bus bus;
            bus.trigger(*cue.samples, 1.f, 0.f, cue.voice);
            float out[2]{};
            bus.mix(out, 1, 2, 1.f);
            assert(out[0] == (japanese ? -id : id)/32768.f && out[1] == out[0]);
        }
    }
    for (const std::string key : {"triangle_fx", "boost", "damage", "rings", "parry", "impactXL"})
    {
        bank[key] = {1, 1};
        bank["ja/"+key] = {2, 2};
        const auto cue = selectCue(bank, key, true);
        assert(!cue.voice && cue.samples == &bank.at(key));
    }
    for (const std::string key : {"hurt1","hurt2"}) {
        bank[key]={5,5};
        assert(!selectCue(bank,key,true).samples);
        bank["ja/"+key]={8,8};
        for (bool ja : {true,false}) {
            assert(!selectCue(bank,key,ja).samples);
            assert(!selectCue(bank,"ja/"+key,ja).samples);
        }
    }
    assert(!selectCue(bank, "unknown", true).samples);

    // Interleaved front/rear pairs from the shield player. Every held update
    // must advance the same cursor until release, even across a pause.
    Bank shared;
    shared["shield/boost"] = {1200,-600,500,-200, 1000,-500,400,-100};
    shared["shield/boostLoop"] = {700,-300,150,-50, 500,-100,50,-25};
    for (unsigned channels : {2u,6u})
    {
        Bus bus;
        auto frame = [&](int l, int r, int sl, int sr, bool play = true, float gain = 1.f) {
            float out[6]{};
            bus.mix(out,1,channels,gain,play);
            assert(out[0]==(l+(channels==2 ? sl : 0))*gain/32768.f);
            assert(out[1]==(r+(channels==2 ? sr : 0))*gain/32768.f);
            assert(out[2]==0 && out[3]==0);
            assert(out[4]==(channels==6 ? sl : 0)*gain/32768.f);
            assert(out[5]==(channels==6 ? sr : 0)*gain/32768.f);
        };
        bus.flightBoost(true,shared);
        frame(1200,-600,500,-200);
        bus.flightBoost(true,shared);
        frame(0,0,0,0,false);
        frame(1000,-500,400,-100,true,.5f);
        frame(700,-300,150,-50);
        frame(500,-100,50,-25);
        frame(700,-300,150,-50,true,0);
        frame(500,-100,50,-25);
        bus.flightBoost(false,shared);
        std::vector<float> release(22080*channels);
        bus.mix(release.data(),22080,channels,1.f);
        frame(0,0,0,0);
        bus.flightBoost(true,shared);
        frame(1200,-600,500,-200);
        bus.clear();
        frame(0,0,0,0);
        bus.trigger(shared.at("shield/boost"),1.f,0,false,true);
        frame(1200,-600,500,-200);
        frame(1000,-500,400,-100);
        frame(0,0,0,0);
    }
}
