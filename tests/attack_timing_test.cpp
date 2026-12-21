#ifdef NDEBUG
#undef NDEBUG
#endif
#include "phoenix_battle.h"
#include "dragoon_fight.h"
#include <cassert>
#include <cstdio>
#include <set>

namespace
{
using namespace Phoenix;
using Move = Fight::NightMove;

Fight setup(unsigned seed, unsigned stage, int strikes, int round = 0)
{
    Fight f;
    f.timing.state = seed;
    f.startTrial(stage);
    f.round = round;
    f.strikes = strikes;
    f.sonic = {0, 16, 24};
    f.enter(Phase::Orbit);
    if (stage==1 && strikes)
        while (f.nightMove()!=(strikes==2 ? Move::Spin : Move::Triple)) f.scheduleNight();
    return f;
}

bool counter(Fight f, bool fixed)
{
    const bool titan = f.trial == 1;
    const int initial = f.strikes;
    f.guards=titan ? 1 : 3;
    for (int i=0; i<400 && f.phase==Phase::Orbit && f.strikes==initial; ++i)
    {
        const int old = titan ? Fight::ClubHits[std::min(2,f.dives)] : Fight::SweepHit;
        Pad p{};
        if (f.frame==(fixed ? old : f.trialContact())-7) p.tap=Guard;
        f.advance(p);
    }
    return f.vulnerable();
}

bool drill(Dragoon::Fight f, int before)
{
    const int duration = f.drillTicks();
    for (int i=0; i<duration; ++i)
    {
        assert(f.swipeAge()==i-duration);
        f.step({0, i==before ? 8u : 0u});
    }
    assert(f.swipeAge()==0);
    return f.open();
}

bool dive(Fight f, int before)
{
    const int duration=f.diveTime();
    for (int i=0; i<duration; ++i)
    {
        Pad p{};
        if (i==before) p.tap=Guard;
        f.advance(p);
    }
    return f.guards==1;
}

// These checks deliberately know nothing about a particular arena. A new
// boss consumes this same clock and only supplies reach and hit information.
void superCombat()
{
    using Player=TitanFlight::Combat;
    for (unsigned key:{1u,2u,4u,5u,6u})
    {
        Player p;
        p.charges=3;
        p.record(Cross);
        p.record(Triangle);
        p.record(key,Boost);
        assert(!p.pendingFinish && p.charged() && !p.queued);
        for (int t=0;t<90;++t) assert(p.advanceCombat(t,true)==Player::None);
        p.loseCharge();
        assert(!p.charges && !p.landedBeats);
    }
    static_assert(Player::Recovery==80 && Player::ComboFrames==90);
    for (int mask=0; mask<16; ++mask)
        for (bool inReach : {false,true})
        {
            Player p;
            p.charges=Player::Required-1;
            for (int t=0;t<=Player::Recovery;++t)
            {
                p.record(t==0 || t==8 ? Cross : t==17 ? Circle : t==53 ? Triangle : 0);
                const auto event=p.advanceCombat(t,inReach);
                if (t<Player::Recovery) assert(p.pose==t);
                int beat=p.contactIndex();
                if (beat>=0 && (mask & (1<<beat)))
                {
                    bool award=p.connect(beat);
                    assert(award==(mask==15 && beat==3));
                    assert(!p.connect(beat)); // duplicate projected rays
                }
                assert(p.charged()==(mask==15 && t>=Player::Contact[3]));
                assert((event==Player::Finish)==(t==Player::Recovery && inReach && mask==15));
            }
        }
    // A simultaneous O + Triangle is resolved before a kick begins.
    // Test every input tick once frame 32 has actually been drawn.
    for (int tick=Player::KickStart+1;tick<=Player::ComboFrames;++tick)
    {
        Player p;
        p.charges=Player::Required;
        p.record(Circle);
        for (int t=Player::KickStart;t<=std::max(tick,Player::Recovery);++t)
        {
            if (t==tick) p.record(Triangle);
            auto a=p.advanceCombat(t,true);
            assert((a==Player::Finish)==(t==std::max(tick,Player::Recovery)));
        }
    }
    Player p;
    int guard=0, cooldown=0, anim=0;
    assert(p.beginGuard(Guard,guard,cooldown,anim));
    assert(!p.beginGuard(Guard,guard,cooldown,anim));
    p.record(Cross);
    p.record(Cross);
    p.record(Circle);
    for (;anim>Player::GuardRecovery;--anim)
        assert(p.advanceCombat(0,true,anim)==Player::None);
    assert(p.advanceCombat(1,true,anim)==Player::Left && p.pose==0 && p.queued==2);
    // Single strikes, both fists, and a complete string all animate at
    // long range while steering. None can turn a miss into a stored hit.
    for (unsigned stage : {0u,1u,2u})
        for (int route=0;route<4;++route)
        {
            Fight f;
            if (stage) f=setup(43,stage,0);
            else { f.bird=-Z*Fight::Rim+Y*16; f.enter(Phase::Orbit); }
            f.sonic=Y*16+Z*42;
            Vec start=f.sonic;
            for (int t=0;t<33;++t)
            {
                Pad pad{};
                pad.x=.8f;
                pad.held=0;
                if (t==0) pad.tap=route==0 ? Circle : Cross;
                if (route>=2 && t==9) pad.tap=Cross;
                if (route==3 && t==22) pad.tap=Circle;
                f.advance(pad);
                assert(!f.charges && !f.landedBeats && !f.comboDamage);
                if (!t) assert(f.pose==(route==0 ? Player::KickStart : 0));
                if (t==16 && route>=2) assert(f.pose==Player::PunchFrames);
                if (t==32 && route==3) assert(f.pose==Player::KickStart);
            }
            assert(len(f.sonic-start)>2.f);
        }
}

void activeOffense()
{
    for (unsigned stage : {0u, 1u, 2u})
    {
        Fight f;
        if (stage) f=setup(19,stage,1);
        else
        {
            f.bird=-Z*Fight::Rim + Y*f.orbitHeight(0);
            f.enter(Phase::Orbit);
        }
        f.sonic=f.bird+Z*(stage ? f.trialRadius()+3 : 11.f);
        if(stage==2) f.offsets[0]=18; // This fixture needs the first 81 ticks clear.
        auto missed=f, escaped=f;
        missed.sonic=Z*42 + Y*15;
        for (int i=0;i<=61;++i)
        {
            Pad input{};
            if (i==0 || i==9) input.tap=Cross;
            if (i==23) input.tap=Circle;
            f.advance(input);
            missed.advance(input);
            if (i==12) escaped.sonic=Z*42 + Y*15;
            escaped.advance(input);
            assert(f.phase==Phase::Orbit && f.guards==0);
        }
        assert(missed.charges==0 && missed.comboDamage==0 && missed.pose==61);
        if (!stage)
        {
            assert(f.health==100-Fight::BodyDamage && !f.charges && !f.comboDamage);
            assert(!escaped.charges && !escaped.comboDamage);
            continue;
        }
        assert(f.charges==1 && f.comboDamage==6);
        assert(escaped.charges==0 && escaped.comboDamage==1);
        Pad finish{};
        finish.tap=Triangle;
        f.advance(finish);
        assert(f.phase==Phase::Orbit);
        f.charges=missed.charges=3;
        f.advance(finish);
        missed.advance(finish);
        assert(f.spinning() && f.phase==Phase::Orbit);
        for (int i=64;i<=Fight::Recovery;++i)
        {
            f.advance({});
            missed.advance({});
            if (i<Fight::Recovery) assert(f.phase==Phase::Orbit);
        }
        assert(f.phase==Phase::Rush && f.liveFinish && f.guards==0);
        assert(missed.phase==Phase::Orbit);
    }
}

void tracking()
{
    for (auto start : {setup(42,1,1),setup(42,1,2),setup(42,2,1),setup(42,2,2),setup(42,2,4)})
        for (int sector=0;sector<16;++sector)
            for (int side : {-1,1})
                for (bool guard : {false,true})
                {
                    auto f=start;
                    f.sonic=radial(sector*Pi/8)*40+Y*18;
                    f.frame=f.trialContact()-31;
                    for (int i=0;i<31;++i)
                    {
                        Pad p{};
                        p.x=float(side);
                        p.held=Boost;
                        if (i==25 && guard) {p.held=0; p.tap=Guard;}
                        f.advance(p);
                    }
                    assert(f.guards==int(guard));
                    assert(f.health==(guard ? 100 : 75));
                    assert(len(f.strikePoint()-f.sonic)<.01f);
                }
    auto jump=setup(21,2,0);
    jump.frame=(32+Fight::BodyHit)/2;
    jump.sonic=jump.bird+Z*18;
    assert(!jump.close());
    jump.sonic.y=32;
    assert(jump.close());
    jump.charges=3;
    Pad triangle{};
    triangle.tap=Triangle;
    jump.advance(triangle);
    assert(jump.phase==Phase::Rush && jump.launchLift>26);
}

void checkDome()
{
    for (int stage : {1,2})
        for (int a=0; a<16; ++a)
            for (float h : {5.f,16.f,31.f})
            {
                Vec dir=radial(a*Pi/8);
                auto f=setup(42,stage,0);
                f.sonic=dir*19+Y*h;
                f.look=dir; // The test begins after the aim lock.
                f.frame=f.trialContact()-24;
                auto escape=f, late=f;
                for (int i=0; i<62; ++i)
                {
                    Pad p{};
                    if (i==25) p.tap=Guard;
                    f.advance(p);
                    Pad retreat{};
                    retreat.y=-1;
                    retreat.held=Boost;
                    escape.advance(retreat);
                    late.advance(i>=32 ? retreat : Pad{});
                }
                assert(f.waveHit && f.health==40 && !f.vulnerable());
                assert(late.health==40 && !late.vulnerable());
                assert(escape.health==100 && !escape.waveHit);
                assert(len(flat(f.sonic)-dir*Fight::NightRim)<.001f);
                auto hit=setup(42,stage,1);
                hit.sonic=dir*23+Y*h;
                hit.damage(25,hit.bird);
                for (int t=0;t<Fight::RimFlight;++t) hit.advance({});
                assert(len(flat(hit.sonic)-dir*Fight::NightRim)<.001f);
                assert(hit.health==75);
            }
}
}

int main()
{
    static_assert(Fight::NightRim-Fight::DomeRange >= 10.f);
    for (auto f : {setup(32,1,2,1),setup(32,2,1),setup(32,2,2),setup(32,2,4)})
    {
        while (f.frame+1 < f.trialContact()) f.advance({});
        assert(f.health==100);
        auto glancing=f, high=f, guarded=f, strike=f;
        glancing.sonic = Vec{13,16,20};
        high.sonic.y+=9;
        glancing.advance({});
        high.advance({});
        strike.advance({});
        Pad block{};
        block.tap=Guard;
        guarded.advance(block);
        assert(glancing.health==75 && high.health==75);
        assert(guarded.health==100 && guarded.parried);
        assert(strike.health==75);
    }
    for (bool sea : {false,true})
    {
        ArenaCollision surface;
        float z=Fight::NightRim;
        if (!sea) surface.add({-4,.04f,z-3},{4,.04f,z-3},{0,.04f,z+3});
        auto f=setup(21,2,0);
        f.damage(100,{});
        for(int i=0;i<Fight::Land;++i) f.advance({},&surface);
        assert(f.waterLanding==sea);
        assert((f.sonic.y<0)==sea);
        if (sea) assert(f.soundCount==1 && f.sounds[0].name=="trial/splash");
        for (int i=0;i<12;++i) f.advance({},&surface);
        assert(sea ? f.sonic.y<Fight::Sea-3 : f.sonic.y>.22f);
    }
    static_assert(Fight::ParryTicks==15 && Dragoon::Fight::ParryTicks==15);
    superCombat();
    activeOffense();
    tracking();
    checkDome();
    for (unsigned stage : {1u,2u})
    {
        auto f=setup(19,stage,0);
        f.sonic=Z*Fight::NightRim+Y*16;
        int first=-1;
        for (int pass=0;pass<2;++pass)
        {
            f.strikes=0;
            f.enter(Phase::Orbit);
            while (f.frame+1<f.trialContact()) f.advance({});
            assert(f.breakAt==first);
            f.advance({});
            if (!pass) first=f.tick;
            assert(f.waveAt==f.tick && f.breakAt==first);
            int sound=0;
            for (int j=0;j<40;++j)
            {
                f.advance({});
                for (int k=0;k<f.soundCount;++k)
                    sound+=f.sounds[k].name==(stage==1 ? "bird/towerbreak" : "trial/crack");
            }
            assert(sound==(stage==2 && pass==0) && f.health==100);
        }
        f.damage(100,{});
        for (int i=0;i<Fight::RetryTime+5;++i) f.advance({});
        assert(f.phase==Phase::Arrival && f.trial==stage && f.breakAt<0);
    }
    // Exercise every interruption point, including an unguarded hit.
    for (unsigned stage : {1u,2u})
        for (int mask=0;mask<16;++mask)
        {
            auto f=setup(42,stage,0);
            int streak=0;
            for (int i=0;i<4;++i)
            {
                f.strikes=i+1;
                f.scheduleNight();
                f.dives=0;
                f.sonic=Z*20+Y*15;
                f.look=Z;
                f.swingAim=f.sonic;
                f.frame=f.trialContact();
                f.parry=(mask>>i)&1;
                f.sonic.x+=12;
                f.attackTrial();
                streak=(mask & (1<<i)) ? streak+1 : 0;
                assert(f.guards==streak && f.vulnerable()==(streak==4));
            }
        }
    constexpr int N=512;
    std::set<int> chains;
    std::array<int,4> old{};
    std::array<std::set<int>,8> samples;
    for (int i=0;i<N;++i)
    {
        const unsigned seed=0x9e3779b9u*(i+1);
        auto route=setup(seed,1,0,i%3);
        assert(route.nightMove()==Move::Wave);
        int bits=0;
        for (int m=0;m<4;++m)
        {
            route.nextNightMove();
            bits=2*bits+int(route.nightMove()==Move::Spin);
        }
        chains.insert(bits);
        auto club=setup(seed,1,1);
        auto sweep=setup(seed,2,4);
        auto spin=setup(seed,1,2,1);
        auto hand=setup(seed,2,1);
        for (auto f : {club,sweep,spin,hand})
        {
            const auto state=f.timing.state;
            const int contact=f.trialContact();
            const int base=f.nightMove()==Move::Triple ? Fight::ClubHits[0] :
                f.nightMove()==Move::Spin ? Fight::SpinHit :
                f.nightMove()==Move::Stretch ? Fight::StretchHit : Fight::SweepHit;
            assert(f.motionFrame(float(contact))==float(base));
            for (int t=1;t<=f.moveLength();++t)
                assert(f.motionFrame(float(t))>f.motionFrame(float(t-1)));
            assert(f.timing.state==state);
        }
        for (int k=0;k<3;++k)
        {
            int hit=club.clubHit(k);
            samples[k].insert(hit-(k ? club.clubHit(k-1):0));
            for (int t=-14;t<=5;++t)
                assert(club.motionFrame(float(hit+t))==float(Fight::ClubHits[k]+t));
        }
        samples[3].insert(spin.trialContact());
        samples[4].insert(hand.trialContact());
        samples[5].insert(sweep.trialContact());
        assert(counter(club,false) && counter(sweep,false));
        old[0]+=counter(club,true);
        old[1]+=counter(sweep,true);
        Fight bird;
        bird.timing.state=seed;
        bird.enter(Phase::Bank);
        bird.bird={0,32,-76};
        bird.enter(Phase::Dive);
        samples[6].insert(bird.diveTime());
        assert(dive(bird,bird.diveTime()-7));
        old[2]+=dive(bird,Fight::Impact-7);
        Dragoon::Fight egg;
        egg.timing.state=seed;
        egg.enter(Dragoon::Phase::Drill);
        samples[7].insert(egg.drillTicks());
        assert(drill(egg,egg.drillTicks()-7));
        old[3]+=drill(egg,Dragoon::Fight::SwipeContact-7);
        for (int k=0;k<5;++k)
        {
            int last=egg.drillTicks();
            egg.enter(Dragoon::Phase::Drill);
            assert(std::abs(last-egg.drillTicks())>=7);
            last=bird.diveTime();
            bird.enter(Phase::Turn);
            assert(std::abs(last-bird.diveTime())>=7);
            last=hand.trialContact();
            hand.scheduleNight();
            assert(std::abs(last-hand.trialContact())>=7);
        }
    }
    assert(chains.size()==16);
    for (const auto &s : samples)
    {
        assert(s.size()>=20);
        std::printf("ticks %d..%d (%zu choices)\n",*s.begin(),*s.rbegin(),s.size());
    }
    for (int v:old) assert(v>0 && v<N*3/4);
    std::printf("Old inputs succeeded in %d, %d, %d, %d of %d trials. Timed inputs passed all.\n",
        old[0],old[1],old[2],old[3],N);
}
