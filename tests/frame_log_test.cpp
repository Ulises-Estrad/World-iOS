#include "frame_log.h"
#include <cassert>
#include <future>
#include <vector>

using namespace std::chrono_literals;

namespace
{
std::vector<FrameLogLine> received;
std::promise<void> writerStarted, resumeWriter;
void BlockedSink(const FrameLogLine& line)
{
    if (line.text == "stall")
    {
        writerStarted.set_value();
        resumeWriter.get_future().wait();
    }
    received.push_back(line);
}
}

int main()
{
    auto* file = std::tmpfile();
    assert(file);
    {
        FrameLog<4> writer(BlockedSink);
        assert(writer.Submit({123, "stall", file}));
        assert(writerStarted.get_future().wait_for(5s) == std::future_status::ready);
        auto producer = std::async(std::launch::async, [&writer, file] {
            std::string text = "queued";
            for (int i = 0; i < 4; ++i)
            {
                assert(writer.Submit({124 + i, text + std::to_string(i), i % 2 ? file : nullptr}));
            }
            assert(!writer.Submit({999, "overflow", nullptr}));
        });
        // A blocked file write must not stop the frame producer, even at capacity.
        const auto ready = producer.wait_for(2s);
        resumeWriter.set_value();
        assert(ready == std::future_status::ready);
        producer.get();
        assert(writer.Dropped() == 1);
    }
    assert(received.size() == 5 && received[0].capturedMs == 123);
    for (int i = 0; i < 4; ++i)
    {
        const auto& s = received[i + 1];
        assert(s.text == "queued" + std::to_string(i) && s.capturedMs == 124 + i);
        assert(s.session == (i % 2 ? file : nullptr));
    }
    std::fclose(file);
    received.clear();
    {
        FrameLog<64> writer(BlockedSink);
        std::vector<std::thread> producers;
        for (int t = 0; t < 4; ++t)
            producers.emplace_back([&writer, t] {
                for (int i = 0; i < 1000; ++i)
                {
                    while (!writer.Submit({i, std::to_string(t), nullptr}))
                        std::this_thread::yield();
                }
            });
        for (auto& producer : producers) producer.join();
    }
    int indices[4]{};
    assert(received.size() == 4000);
    for (const auto& s : received) assert(s.capturedMs == indices[std::stoi(s.text)]++);
}
