#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include "titan_flight.h"

// Exercise the same launch and flight code used by the live actor.
// This fixture uses a small scalar vector in place of the render matrices.
struct V
{
    float x,y,z;
    V operator+(V p) const { return {x+p.x,y+p.y,z+p.z}; }
    V operator-(V p) const { return {x-p.x,y-p.y,z-p.z}; }
    V operator*(float k) const { return {x*k,y*k,z*k}; }
};
static float dot3(V a,V b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
static float length3(V a) { return std::sqrt(dot3(a,a)); }
static V unit(V a) { return a*(1.f/length3(a)); }
#include "titan_seeker.inl"


static bool hit(Seeker shot, V player, V step)
{
    for (int t=0;t<Seeker::Lifetime;++t)
    {
        V start=player-shot.pos;
        player=player+step;
        shot.advance();
        V shift=(player-shot.pos)-start;
        float u=std::clamp(-dot3(start,shift)/std::max(dot3(shift,shift),.0000001f),0.f,1.f);
        if (length3(start+shift*u)<=.034f+shot.radius) return true;
    }
    return false;
}

int main()
{
    V player{0,-.6f,136.f};
    for (int i=0;i<7;++i)
    for (int pace=Seeker::MinSpeed;pace<=Seeker::MaxSpeed;++pace)
    for (int phase=0;phase<8;++phase)
    {
        float a=(i-3)*.605f, wave=phase*.78539816f;
        V head{std::sin(a)*(14.7f+.9f*std::cos(wave)),
               1.8f+10.8f*std::cos(a)+.9f*std::sin(wave),
               -1.8f+1.6f*std::sin(wave*.75f)};
        Seeker s=Seeker::fire(head,player,pace);
        assert(length3(s.speed)<TitanFlight::Boost);
        assert(hit(s,player,{}));
        assert(!hit(s,player,unit(V{}-player)*TitanFlight::Boost));
        assert(!hit(s,player,V{TitanFlight::Boost,0,0}));
        assert(!hit(s,player,V{-TitanFlight::Boost,0,0}));
        V close{0,0,20};
        s=Seeker::fire(head,close,pace);
        V away=unit(close-head);
        assert(!hit(s,close,away*TitanFlight::Boost));
        assert(hit(s,close,away*TitanFlight::Cruise));
        // Flying directly into an oncoming shot still collides.
        assert(hit(s,close,away*(-TitanFlight::Boost)));
    }
}
