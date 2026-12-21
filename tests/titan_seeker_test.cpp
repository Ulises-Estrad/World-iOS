#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include "titan_flight.h"

// Exercise the same tracking and commitment code used by the live actor.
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
static float ease(float a)
{
    a=std::clamp(a,0.f,1.f);
    return a*a*(3-2*a);
}
#include "titan_seeker.inl"

static bool reaches(V head,float pace,int coast,int run,int side)
{
    V player{0,-.6f,136};
    V velocity{};
    Seeker s{head,unit(player-head)*pace,head};
    s.coastTicks=coast;
    V released{};
    for (int t=0;t<175;++t)
    {
        V prev=player, old=s.pos;
        V desired=unit(V{}-player);
        if (side && s.committed) desired={float(side),0,0};
        if (t>=run)
        {
            velocity=velocity+(desired*TitanFlight::Boost-velocity)*TitanFlight::Acceleration;
            player=player+velocity;
        }
        bool ballistic=s.committed;
        s.steer(player,player-prev);
        if (s.committed && !ballistic) released=s.speed;
        if (ballistic) assert(length3(released-s.speed)==0);
        assert(std::abs(length3(s.speed)-pace)<.00005f);
        s.pos=s.pos+s.speed;
        ++s.age;
        V start=prev-old;
        V shift=(player-s.pos)-start;
        float u=std::clamp(-dot3(start,shift)/std::max(dot3(shift,shift),.0000001f),0.f,1.f);
        if (length3(start+shift*u)<=.034f+s.radius) return true;
        if (dot3(player-s.pos,s.speed)<0) return false;
    }
    assert(false);
    return false;
}

int main()
{
    int cases=0,hits=0,dodged=0;
    for (int i=0;i<7;++i)
    for (int speed=105;speed<=147;++speed)
    for (int phase=0;phase<8;++phase)
    for (int run : {0,8,19,27})
    {
        float a=(i-3)*.605f, wave=phase*.78539816f;
        V head{std::sin(a)*(14.7f+.9f*std::cos(wave)),
               1.8f+10.8f*std::cos(a)+.9f*std::sin(wave),
               -1.8f+1.6f*std::sin(wave*.75f)};
        const int coast=9+2*(i%3);
        ++cases;
        hits+=reaches(head,speed*.01f,coast,run,0);
        for (int side : {-1,1}) dodged+=!reaches(head,speed*.01f,coast,run,side);
    }
    // A past or coincident target cannot turn a projectile around.
    Seeker miss{{0,0,0},{0,0,1.2f},{0,0,0}};
    miss.steer({0,0,-1},{0,0,0});
    assert(miss.committed && miss.speed.z==1.2f);
    std::printf("Hydra straight boost hits %d/%d, late breaks cleared %d/%d\n",hits,cases,dodged,2*cases);
    std::fflush(stdout);
    assert(hits==cases && dodged==2*cases);
}
