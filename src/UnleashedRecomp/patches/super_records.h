#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <string_view>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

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
// The guest truncates fractional seconds when drawing the hundredths.
// For example 4617/60 rounds down to 76.949997f, which would show 76.94.
// Every third tick lands exactly on a hundredth of a second.
inline float displaySeconds(int ticks)
{
    const float seconds = ticks / 60.f;
    if (ticks % 3 == 0 && double(seconds) * 60.0 < ticks)
        return std::nextafter(seconds, seconds + 1.f);
    return seconds;
}
// Each slot is an independent best time in 60 Hz ticks. Never reinterpret
// a Werehog score as a Super Sonic clear. The game still owns SYS-DATA.
struct Best
{
    int ticks=-1;
    float time() const { return ticks<0 ? 5940.f : displaySeconds(ticks); }
    unsigned rank() const { return ticks<0 ? 6 : grade(time()); }
    unsigned score() const { return ticks<0 ? 0 : points(ticks); }
};
inline auto recordPath(std::filesystem::path save,Slot which)
{
    constexpr const char *suffix[]={".super-titan.v1",".super-mother.v1",".super-phoenix.v1",".super-dragoon.v1",
        ".super-master.v1",".super-guardian.v1"};
    return save+=suffix[unsigned(which)];
}
namespace detail
{
// Keep the read, comparison and replacement in one transaction. Windows
// readers can block rename, and a second game can truncate the same .tmp.
struct RecordGuard
{
    RecordGuard(const RecordGuard&) = delete;
    RecordGuard& operator=(const RecordGuard&) = delete;
#if defined(_WIN32)
    HANDLE shared = nullptr;
    bool acquired = false;
    explicit RecordGuard(const std::filesystem::path& file)
    {
        // One mutex per record. A stalled copy of the game must not
        // prevent saving a different profile or a different boss.
        std::error_code ec;
        auto path = std::filesystem::absolute(file, ec).lexically_normal();
        if (ec || path.empty()) return;
        DWORD key{};
        if (!LCMapStringEx(LOCALE_NAME_INVARIANT, LCMAP_HASH | NORM_IGNORECASE,
            path.c_str(), -1, reinterpret_cast<wchar_t*>(&key), sizeof(key), nullptr, nullptr, 0))
            return;
        const auto name = L"Local\\SonicWorldAdventure.SuperRecords." + std::to_wstring(key);
        shared = CreateMutexW(nullptr, FALSE, name.c_str());
        if (!shared) return;
        // A suspended process must not block the menu indefinitely. If its
        // owner exited, the final file is still the last atomic replacement.
        const DWORD status = WaitForSingleObject(shared, 100);
        acquired = status == WAIT_OBJECT_0 || status == WAIT_ABANDONED;
    }
    ~RecordGuard()
    {
        if (acquired) ReleaseMutex(shared);
        if (shared) CloseHandle(shared);
    }
#else
    inline static std::mutex mutex;
    std::lock_guard<std::mutex> local{mutex};
    explicit RecordGuard(const std::filesystem::path&) {}
    static constexpr bool acquired = true;
#endif
};

inline Best readLocked(const std::filesystem::path &file, bool *ioError=nullptr)
{
    std::ifstream in(file);
    int t,check;
    if (!(in>>t>>check))
    {
        if (ioError) *ioError = !in.is_open() || in.bad();
        return {};
    }
    if (t<1 || t>60*60*24*60 || check!=~t) return {};
    return Best{t};
}
}
inline Best read(const std::filesystem::path &save,Slot which)
{
    if (which==Slot::None) return {};
    const auto file=recordPath(save,which);
    detail::RecordGuard guard(file);
    if (!guard.acquired) return {};
    return detail::readLocked(file);
}
inline bool record(const std::filesystem::path &save,Slot which,int ticks,bool* improved=nullptr)
{
    if (improved) *improved=false;
    if (which==Slot::None || ticks<=0 || ticks>60*60*24*60) return false;
    const auto file=recordPath(save,which);
    detail::RecordGuard guard(file);
    if (!guard.acquired) return false;
    std::error_code ec;
    bool ioError=false;
    Best old=detail::readLocked(file,&ioError);
    // A temporary sharing violation must never turn a slower time into a record.
    if (ioError && (std::filesystem::exists(file,ec) || ec)) return false;
    if (old.ticks>0 && old.ticks<=ticks) return true;
    if (!save.parent_path().empty()) std::filesystem::create_directories(save.parent_path(),ec);
    if (ec) return false;
    auto temp=file;
    temp+=".tmp";
    std::ofstream out(temp,std::ios::trunc);
    if (!out.is_open()) return false;
    out<<ticks<<" "<<~ticks<<"\n";
    out.close();
    if (out) std::filesystem::rename(temp,file,ec);
    if (!out || ec)
    {
        std::filesystem::remove(temp,ec);
        return false;
    }
    if (improved) *improved=true;
    return true;
}
// Freeze the entry value once per shield clear, including the whole glide.
// A second death before landing a hit must restore that same checkpoint.
struct Clock
{
    float checkpoint=-1,finalTime=-1;
    float sample(float native,int attempt,bool arriving,bool resetting,bool finish)
    {
        if (finalTime>=0) return finalTime;
        if (attempt>=0) native=displaySeconds(attempt);
        else if (!arriving && checkpoint<0) checkpoint=native;
        if (attempt<0 && resetting && checkpoint>=0) native=checkpoint;
        if (finish) finalTime=native;
        return native;
    }
};
} // namespace SuperRecords
