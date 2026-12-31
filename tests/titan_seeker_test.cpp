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
static V v(float x=0,float y=0,float z=0) { return {x,y,z}; }
static float XMVectorGetX(V p) { return p.x; }
static float XMVectorGetY(V p) { return p.y; }
static float XMVectorGetZ(V p) { return p.z; }
static V XMVectorSetY(V p,float y) { p.y=y; return p; }
#include "titan_seeker.inl"

static bool hit(Seeker shot, V player, V step)
{
    for (;shot.age<shot.lifetime;++shot.age)
    {
        V start=player-shot.pos;
        if (step.x!=0)
        {
            // Camera lock turns a held lateral input into an orbit.
            V tangent=unit(v(player.z,0,-player.x));
            player=player+tangent*step.x;
        }
        else player=player+step;
        V old=shot.speed;
        shot.advance(player);
        assert(length3(shot.speed)<TitanFlight::Boost && length3(shot.speed)>TitanFlight::Cruise);
        assert(length3(unit(old)-unit(shot.speed))<.047f);
        V shift=(player-shot.pos)-start;
        float u=std::clamp(-dot3(start,shift)/std::max(dot3(shift,shift),.0000001f),0.f,1.f);
        if (length3(start+shift*u)<=.034f+shot.radius) return true;
        if (player.z<23.f || length3(player)>136.f) break;
    }
    return false;
}

static void verticalTracking(float sign)
{
    constexpr float limit=.454f;
    for (float side : {-1.f,1.f})
    {
        V axis=v(0,0,1);
        // Offset the beam sideways during the telegraph, then boost
        // diagonally inward for 75 ticks and release into a cruise.
        V player=v(side*8,0,110);
        float yaw=0, pitch=0;
        for (int i=0;i<100;++i)
        {
            float speed=i<75 ? TitanFlight::Boost : TitanFlight::Cruise;
            player=player+unit(v(side*.9f,sign*.3f,-.6f))*speed;
            V previous=axis;
            axis=trackBeam(axis,player,limit);
            float newYaw=std::atan2(axis.x,axis.z);
            float newPitch=std::asin(axis.y);
            assert(side*(newYaw-yaw)>0 && sign*(newPitch-pitch)>0);
            assert(std::abs(length3(axis)-1.f)<.00001f);
            assert(length3(axis-previous)*length3(player)<limit+.012f);
            yaw=newYaw;
            pitch=newPitch;
        }
        // Even a large change of range must leave both axes responsive.
        V near=v(.2f*side,.2f*sign,20);
        assert(length3(trackBeam(v(0,0,1),near,limit)-unit(near))<.00001f);
        V across=trackBeam(unit(v(.01f,0,-1)),v(-1,0,-60),limit);
        assert(across.x<.01f && across.z<0);
    }

    for (float pace : {.79f,1.f,1.42f})
    {
        Rock rock{v(),v(0,0,pace),3.05f};
        rock.aim=v(0,0,80);
        V last{};
        while (rock.pos.z<85)
        {
            float height=sign*std::min(14.f,rock.age*TitanFlight::Cruise);
            bool committed=length3(rock.aim-rock.pos)<=8.f*pace;
            rock.advance(v(20,height,80));
            ++rock.age;
            assert(std::abs(length3(rock.speed)-pace)<.0001f);
            assert(rock.pos.x==0.f);
            if (committed) assert(length3(rock.speed-last)<.0001f);
            last=rock.speed;
        }
        assert(rock.pos.y*sign>6.f);
    }
}

int main()
{
    verticalTracking(1);
    verticalTracking(-1);
    V close{0,0,30};
    for (int pace=Seeker::MinSpeed;pace<=Seeker::MaxSpeed;++pace)
    {
        Seeker shot=Seeker::fire(v(),close,pace,1,v(),136.f);
        assert(!hit(shot,close,v(0,0,TitanFlight::Boost)));
        assert(hit(shot,close,v(0,0,TitanFlight::Cruise)));
        for (float sign : {-1.f,1.f})
        {
            Seeker climbing=shot;
            for (;climbing.age<32;++climbing.age)
                climbing.advance(close+v(0,sign*climbing.age*TitanFlight::Cruise,0));
            assert(climbing.speed.y*sign>0.f);
        }
    }
    for (float y : {-15.f,0.f,19.f})
    {
        int count[6]={};
        for (int i=0;i<7;++i)
        for (int pace=Seeker::MinSpeed;pace<=Seeker::MaxSpeed;++pace)
        for (int phase=0;phase<8;++phase)
        for (int lane=0;lane<3;++lane)
        {
            float a=(i-3)*.605f, wave=phase*.78539816f;
            V head{std::sin(a)*(14.7f+.9f*std::cos(wave)),
                   1.8f+10.8f*std::cos(a)+.9f*std::sin(wave),
                   -1.8f+1.6f*std::sin(wave*.75f)};
            V player{0,y,95.f};
            Seeker s=Seeker::fire(head,player,pace,lane,v(),136.f);
            V end=head+s.speed*float(s.lifetime);
            assert(length3(end)>=136.f-.0001f && length3(end-s.speed)<136.f+.0001f);
            count[0]+=hit(s,player,{});
            count[1]+=hit(s,player,v(0,0,-TitanFlight::Boost));
            count[2]+=hit(s,player,v(TitanFlight::Cruise,0,0));
            count[3]+=hit(s,player,v(TitanFlight::Boost,0,0));
            count[4]+=hit(s,player,v(-TitanFlight::Cruise,0,0));
            count[5]+=hit(s,player,v(-TitanFlight::Boost,0,0));
        }
        constexpr int samples=7*8*8*3;
        assert(count[0]==samples);
        // A direct boost is dangerous at every height. The sweep still misses
        // some individual shots, and a sustained lateral boost evades them.
        assert(count[1]>samples/20 && count[1]<samples);
        assert(count[2]>samples/10 && count[4]>samples/10);
        assert(count[3]==0 && count[5]==0);
        std::printf("y %.1f stationary %d direct %d cruise R %d boost R %d cruise L %d boost L %d\n",y,count[0],count[1],count[2],count[3],count[4],count[5]);
    }
}
