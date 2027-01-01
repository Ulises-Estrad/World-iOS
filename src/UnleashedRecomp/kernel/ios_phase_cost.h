#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>

// Counters belong to the calling thread. Work on a streaming worker must
// never be charged to an unrelated director running concurrently.
namespace IOSPhase
{
using Duration = std::chrono::steady_clock::duration;
inline thread_local Duration contention{};
inline thread_local Duration upload{};

struct Sample
{
    double cpuMs = -1;
    double contentionMs = 0;
    double uploadMs = 0;
};

struct Start
{
    int64_t cpuNs;
    Duration blocked = contention;
    Duration copied = upload;
};

struct Latest
{
    std::atomic<double> cpu{-1}, blocked{0}, copied{0};

    void Finish(const Start& start, int64_t endCpuNs)
    {
        cpu.store(start.cpuNs < 0 || endCpuNs < start.cpuNs
            ? -1.0 : double(endCpuNs - start.cpuNs) / 1000000.0, std::memory_order_relaxed);
        blocked.store(std::chrono::duration<double, std::milli>(contention - start.blocked).count(),
            std::memory_order_relaxed);
        copied.store(std::chrono::duration<double, std::milli>(upload - start.copied).count(),
            std::memory_order_relaxed);
    }

    Sample Read() const
    {
        return {cpu.load(std::memory_order_relaxed), blocked.load(std::memory_order_relaxed),
            copied.load(std::memory_order_relaxed)};
    }
};
}
