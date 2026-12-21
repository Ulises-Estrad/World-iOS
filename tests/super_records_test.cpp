#include "super_records.h"
#include "phoenix_scene.h"
#include <cassert>
#include <chrono>
#include <vector>
using namespace SuperRecords;
int main()
{
    const auto tmp=std::filesystem::temp_directory_path()/("super-qa-"+std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()));
    assert(std::filesystem::create_directory(tmp));
    for (unsigned i=0;i<limits.size();++i)
    {
        const int t=limits[i];
        assert(grade((t-1)/60.f)==i && grade(t/60.f)==i && grade((t+1)/60.f)==i+1);
        assert(points(t)==100000u-i*10000 && points(t-1)>=points(t) && points(t+1)<=points(t));
    }
    static_assert(limits.front()==7200 && grade(120.f)==0 && grade(120.01f)==1);
    static_assert(Best{}.ticks==-1);
    assert(points(limits.back()+7200)==0);
    auto save=tmp/"SYS-DATA";
    std::ofstream(save)<<"legacy";
    for (auto s:{Slot::Titan,Slot::Mother,Slot::Phoenix,Slot::Dragoon,Slot::Master,Slot::Guardian})
    {
        assert(read(save,s).rank()==6);
        assert(record(save,s,9107) && record(save,s,7200) && record(save,s,9107));
        assert(read(save,s).rank()==0 && read(save,s).ticks==7200 && read(save,s).score()==100000);
        assert(read(tmp/"elsewhere",s).ticks<0);
        std::ofstream(recordPath(save,s))<<"240 999";
        assert(read(save,s).ticks<0);
        assert(record(save,s,7200+int(s)));
    }
    for (auto s:{Slot::Titan,Slot::Mother,Slot::Phoenix,Slot::Dragoon,Slot::Master,Slot::Guardian})
    {
        assert(read(save,s).ticks==7200+int(s));
        std::filesystem::remove(recordPath(save,s));
    }
    assert(!record(save,Slot::None,2240));
    std::string word;
    std::ifstream(save)>>word;
    assert(word=="legacy");
    std::filesystem::remove(save);
    std::filesystem::remove(tmp);
    Clock c;
    assert(c.sample(34,-1,true,false,false)==34 && c.checkpoint==-1);
    assert(c.sample(36.25f,-1,false,false,false)==36.25f);
    assert(c.sample(80,-1,false,false,false)==80);
    for (int i=0;i<4;++i) assert(c.sample(95,-1,false,true,false)==36.25f);
    assert(c.sample(45,-1,false,false,true)==45 && c.sample(95,-1,false,false,true)==45);
    c={};
    assert(c.sample(39,60,false,false,false)==1 && c.sample(98,0,false,true,false)==0);
    assert(c.sample(87,60*90,false,false,true)==90 && c.sample(120,7777,false,false,false)==90);
    using namespace Phoenix;
    std::vector<Vertex> mesh(6);
    for (int i=0;i<6;i+=3)
    {
        float z = i ? 3.f : 7.f;
        mesh[i].p = {-1,-1,z};
        mesh[i+1].p = {1,-1,z};
        mesh[i+2].p = {0,1,z};
    }
    Indices ib{0,1,2,5,4,3,4,4,4};
    StrikeSurface a({},Z,10);a.sample(mesh,ib);
    assert(a.finish(.1f) && a.distance==3.f);
    for (auto &p:mesh) p.p.z+=2;
    StrikeSurface b({},Z,10);b.sample(mesh,ib);assert(b.finish(.1f) && b.distance==5.f);
    StrikeSurface miss({},-Z,10);miss.sample(mesh,ib);assert(!miss.finish(2));
    using Combat=TitanFlight::Combat;
    for (unsigned k:{1u,2u,4u,7u})
    {
        Combat f;
        f.charges=3;
        f.record(1);f.record(4);f.record(k,16);
        assert(f.charged() && !f.pendingFinish && f.queued==0 && f.advanceCombat(0,true)==Combat::None);
        f.loseCharge();
        assert(!f.charges && !f.landedBeats);
        assert(Combat::filter(k|8u,16)==8u);
    }
}
