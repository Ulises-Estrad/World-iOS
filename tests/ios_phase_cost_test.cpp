#include "ios_phase_cost.h"

#include <cassert>
#include <chrono>
#include <thread>

int main()
{
    using namespace std::chrono_literals;
    IOSPhase::Latest profiler;
    assert(profiler.Read().cpuMs == -1);
    IOSPhase::contention += 75ms;
    const IOSPhase::Start start{8000000};
    std::thread worker([] {
        IOSPhase::contention += 10ms;
        IOSPhase::upload += 20ms;
    });
    IOSPhase::contention += 2ms;
    IOSPhase::upload += 4ms;
    worker.join();
    profiler.Finish(start, 11000000);
    auto sample = profiler.Read();
    assert(sample.cpuMs == 3 && sample.contentionMs == 2 && sample.uploadMs == 4);
    profiler.Finish({-1}, 32000000);
    sample = profiler.Read();
    assert(sample.cpuMs == -1 && sample.contentionMs == 0 && sample.uploadMs == 0);
    profiler.Finish({43000000}, -1);
    assert(profiler.Read().cpuMs == -1);
}
