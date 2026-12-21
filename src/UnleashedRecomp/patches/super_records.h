#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string_view>

namespace SuperRecords
{
enum class Slot { Titan, Mother, Phoenix, Dragoon, Master, Guardian, None };
inline constexpr Slot slot(std::string_view seq)
{
    if (seq=="GoToMykonosETF") return Slot::Titan;
    if (seq=="GoToSnowETF") return Slot::Mother;
    if (seq=="GoToChinaBoss") return Slot::Phoenix;
    if (seq=="GoToEggManLandBoss") return Slot::Dragoon;
    if (seq=="GoToNYETF") return Slot::Master;
    if (seq=="GoToPetraBoss") return Slot::Guardian;
    return Slot::None;
}
inline constexpr std::array limits{120*60,150*60,180*60,210*60,270*60};
inline constexpr unsigned grade(float seconds)
{
    unsigned result=0;
    for (int t:limits)
        if (seconds >= (t/60*100+1)/100.f) ++result;
    return result;
}
inline constexpr unsigned points(int ticks)
{
    int previous=0;
    unsigned target=100000;
    for (int end:limits)
    {
        if (ticks<=end) return target+unsigned((end-ticks)*10000/(end-previous));
        previous=end;
        target-=10000;
    }
    constexpr int tail=120*60;
    return ticks>=previous+tail ? 0u : unsigned((previous+tail-ticks)*60000/tail);
}
// Each slot is an independent best time in 60 Hz ticks. Never reinterpret
// a Werehog score as a Super Sonic clear. The game still owns SYS-DATA.
struct Best
{
    int ticks=-1;
    float time() const { return ticks<0 ? 5940.f : ticks/60.f; }
    unsigned rank() const { return ticks<0 ? 6 : grade(time()); }
    unsigned score() const { return ticks<0 ? 0 : points(ticks); }
};
inline std::mutex recordMutex;
inline auto recordPath(std::filesystem::path save,Slot which)
{
    constexpr const char *suffix[]={".super-titan.v1",".super-mother.v1",".super-phoenix.v1",".super-dragoon.v1",
        ".super-master.v1",".super-guardian.v1"};
    return save+=suffix[unsigned(which)];
}
inline Best read(const std::filesystem::path &save,Slot which)
{
    if (which==Slot::None) return {};
    std::ifstream in(recordPath(save,which));
    int t,check;
    if (!(in>>t>>check) || t<1 || t>60*60*24*60 || check!=~t) return {};
    return Best{t};
}
inline bool record(const std::filesystem::path &save,Slot which,int ticks)
{
    if (which==Slot::None || ticks<=0 || ticks>60*60*24*60) return false;
    std::lock_guard guard(recordMutex);
    Best old=read(save,which);
    if (old.ticks>0 && old.ticks<=ticks) return true;
    std::error_code ec;
    if (!save.parent_path().empty()) std::filesystem::create_directories(save.parent_path(),ec);
    if (ec) return false;
    const auto file=recordPath(save,which);
    auto temp=file;
    temp+=".tmp";
    std::ofstream out(temp,std::ios::trunc);
    out<<ticks<<" "<<~ticks<<"\n";
    out.close();
    if (!out) return false;
    std::filesystem::rename(temp,file,ec);
    return !ec;
}
// Freeze the entry value once per shield clear, including the whole glide.
// A second death before landing a hit must restore that same checkpoint.
struct Clock
{
    float checkpoint=-1,finalTime=-1;
    float sample(float native,int attempt,bool arriving,bool resetting,bool finish)
    {
        if (finalTime>=0) return finalTime;
        if (attempt>=0) native=attempt/60.f;
        else if (!arriving && checkpoint<0) checkpoint=native;
        if (attempt<0 && resetting && checkpoint>=0) native=checkpoint;
        if (finish) finalTime=native;
        return native;
    }
};
} // namespace SuperRecords
