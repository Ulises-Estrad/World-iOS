#include "frame_limiter_policy.h"
#include "performance_profile.h"

#include <cassert>
#include <cstdint>
#include <limits>

int main()
{
    using IOSPerformance::ParseProfile;
    constexpr auto paced = ParseProfile("retry-paced");
    static_assert(paced.valid && paced.retryBackoff && paced.limiterSleep &&
                  paced.adaptiveSleep && !paced.clearStateCache);
    static_assert(!ParseProfile("retry").adaptiveSleep);
    static_assert(!ParseProfile("all").adaptiveSleep);
    static_assert(!ParseProfile("retry-pace").valid);
    static_assert(FrameLimiterSleepNanoseconds(false, 9900000) == 7000000);
    static_assert(FrameLimiterSleepNanoseconds(true, 9900000) == 9400000);

    FrameSleepGuard guard;
    assert(!guard.SleepNs(-1) && !guard.SleepNs(0));
    assert(!guard.SleepNs(1500000));
    assert(guard.SleepNs(8000000) == 6500000);
    guard.Observe(0, 9999999);
    guard.Observe(400, 399);
    assert(guard.SleepNs(8000000) == 6500000);

    // Mixed 30, 60, 90 and 120 fps caps, including frames that overrun
    // the budget and frames just too short to sleep.
    for (int fps : {30, 60, 90, 120})
    {
        for (int64_t lag : {0, 300000, 1000000, 1700000, 2100000})
        {
            FrameSleepGuard frame;
            for (int i = 0; i < 1000; ++i)
            {
                const int64_t budget = 1000000000 / fps;
                const int64_t left = i % 3 ? budget - 3200000 : i * 1000 - 250000;
                const auto sleep = frame.SleepNs(left);
                if (left <= 500000)
                    assert(sleep == 0);
                if (sleep > 0)
                {
                    const auto margin = left - sleep;
                    assert(margin >= 500000 && margin <= 2500000);
                    if (i >= 320)
                    {
                        assert(margin >= lag + 350000);
                        assert(margin <= lag + 500000);
                    }
                    frame.Observe(sleep, sleep + lag);
                }
            }
        }
    }

    // A rare scheduler interruption must not permanently force busy waits.
    guard.Observe(1, std::numeric_limits<int64_t>::max());
    assert(guard.SleepNs(8000000) == 5500000);
    for (int i = 0; i < 210; ++i)
        guard.Observe(5000000, 5000000);
    assert(guard.SleepNs(8000000) == 7500000);
}
