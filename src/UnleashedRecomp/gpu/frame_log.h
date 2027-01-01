#pragma once

#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>
#include <utility>

// Periodic reports have a capture time and, optionally, an app-owned
// session file. This file stays open for the lifetime of the game.
struct FrameLogLine
{
    int64_t capturedMs{};
    std::string text;
    std::FILE* session{};
};

// One writer preserves report order. Never hold the queue lock across
// file writes, fflush or unified logging. A stalled sink cannot grow an
// unbounded backlog or force the game to wait for space.
template<size_t Capacity = 256>
class FrameLog
{
    static_assert(Capacity > 0);
    using Sink = void (*)(const FrameLogLine&);
    Sink sink;
    std::array<FrameLogLine, Capacity> lines{};
    std::mutex mutex;
    std::condition_variable changed;
    size_t head = 0, count = 0;
    bool stopping = false;
    std::atomic<uint64_t> dropped{0};
    std::atomic<int64_t> peakNs{0};
    std::thread worker;

    void Run()
    {
        using namespace std::chrono;
        for (;;)
        {
            FrameLogLine line;
            {
                std::unique_lock lock(mutex);
                changed.wait(lock, [this] { return count || stopping; });
                if (count == 0) return;
                line = std::move(lines[head]);
                head = (head + 1) % Capacity;
                --count;
            }
            const auto start = steady_clock::now();
            sink(line);
            const int64_t elapsed = duration_cast<nanoseconds>(steady_clock::now() - start).count();
            auto peak = peakNs.load(std::memory_order_relaxed);
            while (peak < elapsed && !peakNs.compare_exchange_weak(peak, elapsed, std::memory_order_relaxed)) {}
        }
    }

public:
    explicit FrameLog(Sink target) : sink(target), worker([this] { Run(); }) {}
    ~FrameLog()
    {
        {
            std::lock_guard lock(mutex);
            stopping = true;
        }
        changed.notify_one();
        worker.join();
    }

    bool Submit(FrameLogLine line)
    {
        bool wake;
        {
            std::lock_guard lock(mutex);
            if (count == Capacity || stopping)
            {
                dropped.fetch_add(1, std::memory_order_relaxed);
                return false;
            }
            wake = count == 0;
            lines[(head + count) % Capacity] = std::move(line);
            ++count;
        }
        if (wake) changed.notify_one();
        return true;
    }

    uint64_t Dropped() const { return dropped.load(std::memory_order_relaxed); }
    double TakeWriterPeakMs() { return peakNs.exchange(0, std::memory_order_relaxed) / 1e6; }
};

void WriteFrameLog(const FrameLogLine& line);
