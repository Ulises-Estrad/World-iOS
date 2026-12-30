#ifdef NDEBUG
#undef NDEBUG
#endif
#include "super_records.h"
#include "phoenix_scene.h"
#include <cassert>
#include <chrono>
#include <vector>
#include <thread>
#include <atomic>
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
    static_assert(!validClear(5940.f,5) && !validClear(5999.99f,5) && !validClear(6000.f,5));
    static_assert(!validClear(0.f,0) && !validClear(20.f,6) && validClear(430.f,5));
    static_assert(dayGrade(17999)==0 && dayGrade(18000)==1);
    static_assert(dayGrade(21000)==2 && dayGrade(24000)==3 && dayGrade(27000)==4 && dayGrade(33000)==5);
    static_assert(slot("GoToAfricaBoss")==Slot::Beetle && slot("GoToEUBoss")==Slot::DevilRay);
    static_assert(slot("GoToBeachBoss")==Slot::Lancer && slot("GoToDarkGaia")==Slot::None);
    for (int t=1; t<600000; ++t)
    {
        const auto seconds=daySeconds(t);
        assert(int(double(seconds)*100)==t);
        assert(int(seconds)*100+int((seconds-int(seconds))*100)==t);
    }
    assert(Best{}.time()==0 && Best{}.rank()==6 && Best{}.score()==0);
    // Both Results and the map truncate the displayed hundredths.
    for (int ticks=0;ticks<100*60*60;++ticks)
    {
        const float shown = Best{ticks}.time();
        const int whole = int(shown);
        assert(whole * 100 + int((shown - whole) * 100) == ticks * 100 / 60);
        assert(int(double(shown) * 100) == ticks * 100 / 60);
        Clock display;
        assert(display.sample(0,ticks,false,false,true) == shown);
    }
    assert(points(limits.back()+7200)==0);
    auto save=tmp/"SYS-DATA";
    std::ofstream(save)<<"legacy";
    {
        constexpr auto act=extra("GoToMykonosActionAct5"), gaia=extra("GoToDarkGaia");
        static_assert(act==Extra::Act5 && gaia==Extra::Gaia);
        static_assert(extra("PlayMykonosActionSub04")==Extra::None);
        static_assert(extra("GoToMykonosETF")==Extra::None);
        bool changed=false;
        assert(stageRecord(save,gaia).rank==6);
        assert(stageRecord(save,act,{12345,90.25f,2}).score==12345);
        assert(stageRecord(save,gaia).seconds==0);
        stageRecord(save,gaia,{9000,83.5f,3},&changed);
        assert(changed && stageRecord(save,gaia).seconds==83.5f);
        stageRecord(save,gaia,{9000,83.5f,3},&changed);
        assert(!changed);
        stageRecord(save,gaia,{9000,90.f,3},&changed);
        assert(!changed && stageRecord(save,gaia).seconds==83.5f);
        stageRecord(save,gaia,{15000,40.f,1},&changed);
        assert(changed && stageRecord(save,gaia).seconds==40.f);
        assert(stageRecord(save,gaia,{1,0.f,0}).rank==1);
        assert(stageRecord(save,act,{15000,99.f,1}).seconds==90.25f);
        const auto best=stageRecord(save,act,{1000,70.f,5});
        assert(best.seconds==70.f && best.score==15000 && best.rank==1);
        assert(stageRecord(tmp/"second",act).rank==6);
        std::string original;
        assert((std::ifstream(save)>>original) && original=="legacy");
        std::filesystem::remove(tmp/"SYS-DATA.act-mykonos-5.v1");
        std::filesystem::remove(tmp/"SYS-DATA.boss-perfect-gaia.v1");
    }
    for (auto boss:{Slot::Beetle,Slot::DevilRay,Slot::Lancer})
    {
        bool better=false;
        auto empty=read(save,boss);
        assert(dayBoss(boss) && empty.rank(boss)==6 && empty.time(boss)==0);
        assert(record(save,boss,18000,&better) && better);
        assert(read(save,boss).rank(boss)==1);
        assert(record(save,boss,17999,&better) && better);
        assert(record(save,boss,22100,&better) && !better);
        assert(read(save,boss).rank(boss)==0 && read(save,boss).time(boss)==daySeconds(17999));
    }
    for (auto boss:{Slot::Beetle,Slot::DevilRay,Slot::Lancer})
        assert(std::filesystem::remove(recordPath(save,boss)));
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
    // The selector can refresh the best time while Results replaces it.
    // A reader must never see a missing score or prevent an improved save.
    constexpr auto slot = Slot::Guardian;
    bool improved=false;
    assert(record(save,slot,7510,&improved) && improved);
    assert(record(save,slot,7510,&improved) && !improved);
    assert(record(save,slot,7511,&improved) && !improved);
    assert(record(save,slot,7500,&improved) && improved);
    assert(!record(save,Slot::None,1,&improved) && !improved);
    const auto bestFile=recordPath(save,slot);
    auto staging=bestFile;
    staging+=".tmp";
    // Failing to open the temporary file must leave the blocking object alone.
    assert(std::filesystem::create_directory(staging));
    improved=true;
    assert(!record(save,slot,7300,&improved) && !improved);
    assert(read(save,slot).ticks==7500 && std::filesystem::is_directory(staging));
    assert(std::filesystem::remove(staging));
#ifdef _WIN32
    // A read-only destination allows a temporary write but rejects replacement.
    using P=std::filesystem::perms;
    using O=std::filesystem::perm_options;
    std::filesystem::permissions(bestFile,P::owner_write|P::group_write|P::others_write,O::remove);
    improved=true;
    assert(!record(save,slot,7300,&improved) && !improved);
    assert(read(save,slot).ticks==7500 && !std::filesystem::exists(staging));
    std::filesystem::permissions(bestFile,P::owner_write,O::add);
    // Simulate another game retaining the transaction across a stale write.
    // An equivalent Windows path must contend. Other records remain writable.
    const auto alternate = tmp / "sys-data";
    const auto other = tmp / "SYS-DATA-2";
    std::atomic<bool> held{}, release{};
    std::thread owner([&] {
        SuperRecords::detail::RecordGuard guard(recordPath(alternate,slot));
        assert(guard.acquired);
        held = true;
        while (!release) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    });
    while (!held) std::this_thread::yield();
    assert(record(other,slot,7290,&improved) && improved);
    assert(record(save,Slot::Master,7400,&improved) && improved);
    assert(!record(save,slot,7330,&improved) && !improved);
    release = true;
    owner.join();
    assert(read(save,slot).ticks == 7500);
    assert(read(other,slot).ticks == 7290 && read(save,Slot::Master).ticks == 7400);
    std::filesystem::remove(recordPath(other,slot));
    std::filesystem::remove(recordPath(save,Slot::Master));
#endif
    std::atomic<bool> start{false};
    std::vector<std::thread> readers;
    for (int i=0;i<3;++i)
        readers.emplace_back([&] {
            while (!start.load()) std::this_thread::yield();
            int last = 7500;
            for (int j=0;j<300;++j)
            {
                const int current = read(save,slot).ticks;
                assert(current>=7199 && current<=last);
                last=current;
            }
        });
    start=true;
    for (int ticks=7270;ticks>=7199;--ticks)
        assert(record(save,slot,ticks));
    for (auto& reader:readers) reader.join();
    assert(read(save,slot).ticks==7199);
    std::filesystem::remove(recordPath(save,slot));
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
