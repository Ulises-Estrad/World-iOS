#include "ios_critical_section.h"
#include <array>
#include <atomic>
#include <cassert>
#include <chrono>
#include <thread>

using namespace std::chrono_literals;

struct Gate
{
    alignas(std::atomic_ref<uint32_t>::required_alignment) uint32_t word = 0;
    unsigned value = 0;
    std::atomic_ref<uint32_t> Owner() { return std::atomic_ref<uint32_t>(word); }
};

int main()
{
    CriticalSectionWaitBucket queue;
    Gate a;
    a.Owner().store(42);
    assert(!queue.Wait(a.Owner(), 42, 1ms));
    assert(a.Owner().load() == 42);
    queue.Release(a.Owner());
    // Unlock before the waiter takes the mutex must also make progress.
    assert(queue.Wait(a.Owner(), 42, 0ms));

    // Exercise two different guest locks hashing into the same bucket.
    // Their owners may change independently, even during registration.
    std::array<Gate, 2> gates;
    constexpr unsigned rounds = 10000;
    std::array<std::thread, 6> threads;
    std::atomic<bool> start{false};
    for (unsigned i = 0; i < threads.size(); ++i)
    {
        threads[i] = std::thread([&, i] {
            while (!start.load(std::memory_order_acquire))
                std::this_thread::yield();
            for (unsigned n = 0; n < rounds; ++n)
            {
                auto& gate = gates[(n + i) % 2];
                auto owner = gate.Owner();
                uint32_t expected = 0;
                while (!owner.compare_exchange_strong(expected, i + 1, std::memory_order_acquire))
                {
                    assert(expected != i + 1);
                    assert(queue.Wait(owner, expected));
                    expected = 0;
                }
                auto value = gate.value;
                if (!(n % 128))
                    std::this_thread::yield();
                assert(owner.load() == i + 1 && gate.value == value);
                gate.value = value + 1;
                queue.Release(owner);
            }
        });
    }
    start.store(true, std::memory_order_release);
    for (auto& thread : threads)
        thread.join();
    for (auto& gate : gates)
    {
        assert(gate.value == rounds * threads.size() / 2);
        assert(!gate.Owner().load());
    }
}
