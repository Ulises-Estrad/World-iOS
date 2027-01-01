#pragma once
#ifdef UNLEASHED_RECOMP_IOS
#include "performance_profile.h"
#include "frame_log.h"
#include "apotos_events.h"
#include "titan_metal.h"
#include <plume_performance.h>
#include <os/logger.h>
#include <user/paths.h>
#include <CoreFoundation/CoreFoundation.h>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>

namespace IOSPerformance
{
inline constexpr const char* Build = "metal-pacing-1.0.25";
struct Config
{
    bool retryBackoff = false;
    bool clearStateCache = false;
    bool limiterSleep = false;
    bool adaptiveSleep = false;
    std::string profile = "baseline";
    bool valid = true;
    bool defaulted = false;
};

inline const Config& GetConfig()
{
    // Read once, before creating renderer/worker threads. Relaunch to switch;
    // changing a Metal resource's ownership policy mid-command is not safe.
    static const Config config = [] {
        Config c;
        const auto path = GetUserPath() / "performance-profile.txt";
        std::error_code ec;
        const bool exists = std::filesystem::exists(path, ec);
        std::string name;
        if (!exists && !ec)
        {
            // Avoid polling an unresolved database item millions of times.
            // Explicit profiles still override this default.
            name = "retry-paced";
            c.defaulted = true;
        }
        else
        {
            std::ifstream input(path);
            char contents[65]{};
            input.read(contents, 64);
            name.assign(contents, static_cast<size_t>(input.gcount()));
            if (input.bad() || !input.eof() || ec)
                name.clear(); // Unreadable/oversized input fails closed.
            const auto first = name.find_first_not_of(" \t\r\n");
            const auto last = name.find_last_not_of(" \t\r\n");
            name = first == std::string::npos ? "" : name.substr(first, last - first + 1);
        }
        const auto choice = ParseProfile(name);
        c.valid = choice.valid;
        c.profile = choice.valid ? name : "baseline";
        c.retryBackoff = choice.retryBackoff;
        c.clearStateCache = choice.clearStateCache;
        c.limiterSleep = choice.limiterSleep;
        c.adaptiveSleep = choice.adaptiveSleep;
        return c;
    }();
    return config;
}

inline std::mutex recordMutex;
inline FILE* recordFile = nullptr;
inline size_t recordBytes = 0;
inline constexpr size_t RecordLimit = 8 * 1024 * 1024;
inline std::string session = "uninitialized";
inline std::string stage = "unknown";
inline std::atomic_bool finalGaia{false}, thermalPressure{false}, dayStage{false};
// An old decision cannot survive a pause, load, movie or stage transition.
inline std::atomic<uint64_t> blurBudgetEpoch{UINT64_MAX};
inline std::string movie = "none";
inline std::atomic_bool apotosCourse{false};
inline std::atomic<uint64_t> eventPumps{0}, nativeWaits{0};
inline std::atomic<bool> loading{true}, paused{false}, suspended{false};
inline std::atomic<uint64_t> stageEpoch{0};
inline bool IsLoading() { return loading.load(std::memory_order_acquire); }
inline bool IsPaused() { return paused.load(std::memory_order_acquire); }
inline bool IsSuspended() { return suspended.load(std::memory_order_acquire); }
inline uint64_t GetStageEpoch() { return stageEpoch.load(std::memory_order_acquire); }

inline std::string SafeToken(std::string text)
{
    if (text.empty()) return "unknown";
    if (text.size() > 128) text.resize(128);
    for (char& c : text)
        if (!(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') &&
            !(c >= '0' && c <= '9') && c != '-' && c != '_' && c != '.') c = '_';
    return text;
}

inline FrameLog<>& Reports()
{
    static FrameLog<> writer(WriteFrameLog);
    return writer;
}

inline int64_t TimestampMs(std::chrono::steady_clock::time_point now)
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
}

inline void Record(const std::string& message)
{
    std::lock_guard lock(recordMutex);
    const auto now = TimestampMs(std::chrono::steady_clock::now());
    auto line = fmt::format("IOS-LAB v1 build={} session={} profile={} monotonic_ms={} stage={} paused={} loading={} suspended={} movie={} {}",
        Build, session, GetConfig().profile, now, stage, IsPaused(), IsLoading(), IsSuspended(), movie, message);
    const auto bytes = line.size() + 1;
    auto* file = recordFile && recordBytes + bytes <= RecordLimit ? recordFile : nullptr;
    if (Reports().Submit({now, std::move(line), file}) && file)
        recordBytes += bytes;
}

inline void SetPaused(bool value)
{
    if (paused.exchange(value, std::memory_order_acq_rel) != value)
    {
        stageEpoch.fetch_add(1, std::memory_order_acq_rel);
        Record("IOS-LAB-PHASE v1 event=pause");
    }
}
inline void SetLoading(bool value)
{
    if (loading.exchange(value, std::memory_order_acq_rel) != value)
    {
        stageEpoch.fetch_add(1, std::memory_order_acq_rel);
        if (value) SetPaused(false);
        Record("IOS-LAB-PHASE v1 event=loading");
    }
}
inline void SetSuspended(bool value)
{
    if (suspended.exchange(value, std::memory_order_acq_rel) != value)
    {
        stageEpoch.fetch_add(1, std::memory_order_acq_rel);
        Record("IOS-LAB-PHASE v1 event=suspended");
    }
}
inline void SetMovie(const std::string& name)
{
    {
        std::lock_guard lock(recordMutex);
        movie = name;
        apotosCourse.store(ApotosEvents::Course(stage, movie), std::memory_order_release);
        stageEpoch.fetch_add(1, std::memory_order_acq_rel);
    }
    Record("IOS-LAB-PHASE v1 event=movie");
}
inline void ObserveStage(const char* name)
{
    const std::string next = SafeToken(name ? name : "unknown");
    {
        std::lock_guard lock(recordMutex);
        if (next == stage) return;
        stage = next;
        apotosCourse.store(ApotosEvents::Course(stage, movie), std::memory_order_release);
        dayStage.store(TitanMetal::dayCourse(stage), std::memory_order_relaxed);
        finalGaia.store(stage=="BossFinalDarkGaia", std::memory_order_relaxed);
        stageEpoch.fetch_add(1, std::memory_order_acq_rel);
    }
    SetPaused(false);
    Record("IOS-LAB-PHASE v1 event=stage");
}

inline std::string BundleString(CFStringRef key)
{
    const auto value = CFBundleGetValueForInfoDictionaryKey(CFBundleGetMainBundle(), key);
    char result[256]{};
    return value && CFGetTypeID(value) == CFStringGetTypeID() &&
        CFStringGetCString(static_cast<CFStringRef>(value), result, sizeof(result), kCFStringEncodingUTF8)
        ? SafeToken(result) : "unknown";
}

inline void Initialize()
{
    static std::once_flag once;
    std::call_once(once, [] {
        const auto& config = GetConfig();
        plume::performance::enabled = true;
        plume::performance::cacheClearState = config.clearStateCache;
        session = std::to_string(std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count());
        std::error_code ec;
        const auto directory = GetUserPath() / "PerformanceLab";
        std::filesystem::create_directories(directory, ec);
        if (!ec)
            recordFile = std::fopen((directory / ("session-" + session + ".log")).c_str(), "wx");
        Record(fmt::format("IOS-LAB-CONFIG v1 retry={} clear_cache={} limiter={} valid={} defaulted={} persistent={} bundle_version={} source={} legacy_retry_marker_ignored=true",
            config.retryBackoff, config.clearStateCache, config.limiterSleep, config.valid,
            config.defaulted, recordFile != nullptr, BundleString(CFSTR("CFBundleVersion")),
            BundleString(CFSTR("PerformanceLabSourceSHA"))));
    });
}

inline void ReportBackendCounters()
{
    using namespace plume::performance;
    const auto read = [](const std::atomic<uint64_t>& counter) { return counter.load(std::memory_order_relaxed); };
    Record(fmt::format("IOS-METAL-COUNTERS v1 partial_color={} partial_color_depth={} cache_uses={} state_created={} state_released={} full_color={} partial_depth={} full_depth={} command_commits={} acquire_commits={} present_commits={} wait_commits={} render_encoders={} residency_adds={} residency_removes={} residency_commits={} create_samples={} create_sample_ns={}",
        read(partialColorClears), read(partialColorClearsWithDepth), read(cachedClearStateUses),
        read(clearDepthStateCreations), read(clearDepthStateReleases), read(fullColorClears),
        read(partialDepthStencilClears), read(fullDepthStencilClears), read(commandBufferCommits),
        read(acquireCommandBufferCommits), read(presentCommandBufferCommits), read(queueWaitCommandBufferCommits),
        read(renderEncoderStarts), read(residencyAdds), read(residencyRemoves), read(residencyCommits),
        read(clearDepthStateCreateSamples), read(clearDepthStateCreateNanoseconds)));
}
}
#endif
