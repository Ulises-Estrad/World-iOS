#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <bit>
#include <cstdint>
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
enum class Slot { Titan, Mother, Phoenix, Dragoon, Master, Guardian, Beetle, DevilRay, Lancer, None };
inline constexpr Slot slot(std::string_view seq)
{
    if (seq=="GoToMykonosETF") return Slot::Titan;
    if (seq=="GoToSnowETF") return Slot::Mother;
    if (seq=="GoToChinaBoss") return Slot::Phoenix;
    if (seq=="GoToEggManLandBoss") return Slot::Dragoon;
    if (seq=="GoToNYETF") return Slot::Master;
    if (seq=="GoToPetraBoss") return Slot::Guardian;
    if (seq=="GoToAfricaBoss") return Slot::Beetle;
    if (seq=="GoToEUBoss") return Slot::DevilRay;
    if (seq=="GoToBeachBoss") return Slot::Lancer;
    return Slot::None;
}
inline constexpr bool dayBoss(Slot which)
{
    return which==Slot::Beetle || which==Slot::DevilRay || which==Slot::Lancer;
}
inline constexpr bool validClear(float seconds, unsigned rank)
{
    // Retail uses both 99:00:00 and 99:59:99 with a real E index for empty
    // records. Rank alone does not distinguish these from a slow clear.
    return rank < 6 && seconds > 0.f && seconds != 5940.f && seconds < 5999.99f;
}
inline constexpr unsigned dayGrade(int hundredths)
{
    constexpr std::array ends{18000, 21000, 24000, 27000, 33000};
    unsigned grade=0;
    for (int end : ends)
        if (hundredths >= end) ++grade;
    return grade;
}
inline float daySeconds(int hundredths)
{
    float seconds = hundredths / 100.f;
    if (double(seconds) * 100.0 < hundredths)
        seconds = std::nextafter(seconds, seconds + 1.f);
    return seconds;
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
// Custom fights use simulation ticks (60 Hz). Retail bosses have their own
// fresh records in displayed hundredths, independent of SYS-DATA points.
struct Best
{
    int ticks=-1;
    float time(Slot slot=Slot::None) const
    {
        if (ticks <= 0) return 0.f;
        return dayBoss(slot) ? daySeconds(ticks) : displaySeconds(ticks);
    }
    unsigned rank(Slot slot=Slot::None) const
    {
        if (ticks <= 0) return 6;
        return dayBoss(slot) ? dayGrade(ticks) : grade(time());
    }
    unsigned score() const { return ticks<0 ? 0 : points(ticks); }
};
// Combat damage changed. Keep the old Super times for rollback and start
// each fight (including Gaia below) on v2. Daytime boss records carry over.
inline auto recordPath(std::filesystem::path save,Slot which)
{
    constexpr const char *suffix[]={".super-titan.v2",".super-mother.v2",".super-phoenix.v2",".super-dragoon.v2",
        ".super-master.v2",".super-guardian.v2",
        ".boss-beetle.v1",".boss-devil-ray.v1",".boss-lancer.v1"};
    static_assert(std::size(suffix) == unsigned(Slot::None));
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
// The custom Act 5 archive inherits the main daytime mission's ID.
// Its native world-map row already exists. Correct the active key before
// the game compares or writes score, time and rank, including on retry.
inline constexpr uint32_t missionKey(uint32_t native,bool act5)
{
    return act5 && native==60040 ? 60070 : native;
}
// Only the second Gaia phase is playable here. Use its frozen finishing
// clock and the actual rank table rather than the full story record.
struct Clear
{
    uint32_t score=0;
    float seconds=0;
    uint32_t rank=6;
};
inline Clear gaiaRecord(std::filesystem::path save, Clear run={}, bool* improved=nullptr)
{
    if (improved) *improved=false;
    if (save.empty()) return {};
    save += ".boss-perfect-gaia.v2";
    detail::RecordGuard guard(save);
    if (!guard.acquired) return {};
    Clear best;
    std::error_code ec;
    if (std::filesystem::exists(save,ec))
    {
        std::ifstream in(save);
        uint32_t score,bits,rank,check;
        if (in>>score>>bits>>rank>>check && check==~(score^bits^rank) &&
            validClear(std::bit_cast<float>(bits),rank))
            best={score,std::bit_cast<float>(bits),rank};
        else if (!in.is_open() || in.bad()) return {};
    }
    if (ec || !validClear(run.seconds,run.rank)) return best;
    const bool faster=!best.seconds || run.seconds<best.seconds;
    if (!faster) return best;
    if (save.has_parent_path()) std::filesystem::create_directories(save.parent_path(),ec);
    if (ec) return best;
    auto temp=save;
    temp+=".tmp";
    std::ofstream out(temp,std::ios::trunc);
    const auto bits=std::bit_cast<uint32_t>(run.seconds);
    out<<run.score<<" "<<bits<<" "<<run.rank<<" "<<~(run.score^bits^run.rank)<<"\n";
    out.close();
    if (out) std::filesystem::rename(temp,save,ec);
    if (!out || ec)
    {
        std::filesystem::remove(temp,ec);
        return best;
    }
    if (improved) *improved=true;
    return run;
}
// Boss rows have their own records. An old native clear must not restore a
// piece while the currently displayed boss record is empty.
inline bool clearedForMap(const std::filesystem::path& profile,std::string_view sequence,bool nativeClear)
{
    const auto which=slot(sequence);
    if (which!=Slot::None) {
        const auto best=read(profile,which);
        return validClear(best.time(which),best.rank(which));
    }
    if (sequence=="GoToDarkGaia") {
        const auto best=gaiaRecord(profile);
        return validClear(best.seconds,best.rank);
    }
    return nativeClear;
}
// Freeze the entry value once per shield clear, including the whole glide.
// A second death before landing a hit must restore that same checkpoint.
struct Clock
{
    float checkpoint=-1,finalTime=-1;
    float sample(float native,int attempt,bool arriving,bool resetting,bool finish,int retryTicks=-1)
    {
        if (finalTime>=0) return finalTime;
        if (attempt>=0) native=displaySeconds(attempt);
        else if (!arriving && checkpoint<0) checkpoint=native;
        // A native death reload creates a fresh timer and bypasses retryFrame.
        if (attempt<0 && checkpoint>=0) {
            if (resetting) native=checkpoint;
            else if (retryTicks>=0) native=checkpoint+retryTicks/60.f;
        }
        if (finish) finalTime=native;
        return native;
    }
};
} // namespace SuperRecords
