#include "ios_render_submission.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <future>
#include <thread>
#include <random>
#include <cstdint>

struct Command
{
    unsigned source, sequence;
};

void TestConstantUploads()
{
    // Exercise the register blocks of both shaders. The baseline always
    // uploads. A skipped binding must represent exactly the same bytes.
    std::mt19937 random(9417);
    for (const auto size : {0x400u, 0x380u})
    {
        std::array<uint32_t, 0x400> input{}, baseline{}, shadow{}, resident{};
        bool dirty = true;
        unsigned skipped = 0;
        for (int i = 0; i < 20000; ++i)
        {
            if (i % 113 == 0) dirty = true; // invalidation before equal data
            const auto first = (random() % (size / 16)) * 16;
            const auto count = (1 + random() % ((size - first) / 16)) * 16;
            std::copy_n(baseline.data() + first, count, input.data());
            if (i % 4 == 0) input[count - 1] ^= 0x80000000u;
            if (i % 4 == 1) input[0] = 0x7fc00000 | (random() & 0x3fffff);
            if (i % 4 == 2) input[count / 2] = random();
            std::copy_n(input.data(), count, baseline.data() + first);
            if (!IOSRender::CanReuseConstants(dirty, shadow.data() + first, input.data(), count * sizeof(uint32_t)))
            {
                std::copy_n(input.data(), count, shadow.data() + first);
                dirty = true;
            }
            else
            {
                assert(!dirty);
                ++skipped;
            }
            if (i % 5 != 0)
            {
                if (dirty) resident = shadow;
                dirty = false;
                assert(resident == baseline);
            }
        }
        assert(skipped > 1000);
    }
}

int main()
{
    TestConstantUploads();
    auto& queue = IOSRenderQueue<Command>::Instance();
    constexpr unsigned threads = 4, rounds = 6, perThread = 8192;
    std::array<unsigned, threads * rounds> received{};
    auto consumer = std::async(std::launch::async, [&] {
        std::array<Command, 32> batch{};
        for (unsigned total = 0; total < threads * rounds * perThread; )
        {
            const auto n = queue.wait_dequeue_bulk(batch.data(), batch.size());
            assert(n && n <= batch.size());
            for (std::size_t j = 0; j < n; ++j)
            {
                const auto& cmd = batch[j];
                assert(cmd.source < received.size());
                assert(cmd.sequence == received[cmd.source]);
                ++received[cmd.source];
                ++total;
            }
        }
    });

    // Recreate producers while the consumer is draining their predecessors.
    // Only per-producer order is guaranteed by the underlying queue.
    for (unsigned round = 0; round < rounds; ++round)
    {
        std::array<std::thread, threads> producers{};
        for (unsigned i = 0; i < threads; ++i)
        {
            producers[i] = std::thread([&, source = round * threads + i] {
                std::array<Command, 20> batch{};
                for (unsigned index = 0; index < perThread;)
                {
                    assert(queue.enqueue(Command{source, index}));
                    ++index;
                    const auto count = std::min(index % 21, perThread - index);
                    for (unsigned j = 0; j < count; ++j)
                        batch[j] = {source, index++};
                    assert(queue.enqueue_bulk(batch.data(), count));
                }
            });
        }
        for (auto& t : producers) t.join();
    }
    assert(consumer.wait_for(std::chrono::seconds(15)) == std::future_status::ready);
    consumer.get();
    for (auto n : received) assert(n == perThread);
}
