#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>

// A bucket can serve several guest locks. Waking unrelated waiters is safe:
// RtlEnterCriticalSection always rechecks ownership and acquires with CAS.
class CriticalSectionWaitBucket
{
    std::atomic<uint32_t> waiters{0};
    std::mutex mutex;
    std::condition_variable condition;
    uint64_t generation{};

public:
    bool Wait(std::atomic_ref<uint32_t> owner, uint32_t expected,
        std::chrono::milliseconds timeout = std::chrono::seconds(2))
    {
        std::unique_lock lock(mutex);
        const auto before = generation;
        // Publish before testing the owner under the mutex. Paired with the
        // two seq_cst operations in Release, either the waiter observes the
        // unlock or the releaser sees a waiter and takes this mutex.
        waiters.fetch_add(1, std::memory_order_seq_cst);
        const bool changed = condition.wait_for(lock, timeout, [&] {
            return generation != before || owner.load(std::memory_order_seq_cst) != expected;
        });
        waiters.fetch_sub(1, std::memory_order_seq_cst);
        return changed;
    }

    void Release(std::atomic_ref<uint32_t> owner)
    {
        owner.store(0, std::memory_order_seq_cst);
        if (waiters.load(std::memory_order_seq_cst) == 0)
            return;

        {
            std::lock_guard lock(mutex);
            ++generation;
        }
        condition.notify_all();
    }
};
