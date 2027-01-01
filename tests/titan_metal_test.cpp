#include "titan_metal.h"
#include <cassert>
#include <initializer_list>

int main()
{
    using namespace TitanMetal;
    static_assert(dayCourse("ActD_SubMykonos_01") && dayCourse("ActD_MykonosAct5"));
    static_assert(dayCourse("BossDarkGaia1_3Run"));
    static_assert(!dayCourse("unknown") && !dayCourse("WorldMap") && !dayCourse("BossEggDragoon"));
    static_assert(!dayCourse("BossFinalDarkGaia") && !dayCourse("ActN_MykonosAct1"));
    BlurBudget budget;
    // Apotos Act 3. Waiting on the display alone keeps blur. Sustained GPU
    // overload can shed it. A pause, restart or stage switch resets the policy.
    assert(!budget.update(true, 60, 51, 11.6));
    assert(!budget.update(true, 60, 52, 11.7));
    assert(!budget.update(true, 60, 42.5, 16.3));
    assert(budget.update(true, 60, 40.1, 17.6));
    assert(!budget.update(false, 60, 0, 0));
    assert(!budget.update(true, 60, 40, 19)); // isolated spike
    assert(!budget.update(true, 60, 59, 16));
    assert(!budget.update(true, 60, 45, 10)); // CPU/display stalls alone
    assert(!budget.update(true, 60, 45, 10));
    assert(!budget.update(true, 60, 44.8, 15.5));
    assert(budget.update(true, 60, 40.1, 16.4));
    for (int i = 0; i < 6; ++i) assert(budget.update(true, 60, 60, 13.5));
    for (int i = 0; i < 4; ++i) assert(budget.update(true, 60, 60, 11));
    assert(budget.update(true, 60, 60, 0)); // missing GPU timing
    for (int i = 0; i < 4; ++i) assert(budget.update(true, 60, 60, 11));
    assert(!budget.update(true, 60, 60, 11));
    assert(!budget.update(true, 60, 39, 22));
    assert(budget.update(true, 60, 40, 19));
    assert(!budget.update(false, 60, 40, 19)); // phase exit or pause
    assert(!budget.update(true, 60, 40, 19));
    assert(!budget.update(true, 30, 30, 22));
    assert(!budget.update(true, 60, 40, 19));

    WarmPressure pressure;
    auto feed = [&](int count, double interval, double gpu, bool warm = true) {
        unsigned starts = 0;
        for (int i = 0; i < count; ++i)
            starts += pressure.observe(warm, interval, gpu);
        return starts;
    };
    assert(!feed(48, 16.7, 17.0)); // keeping up despite high GPU time
    assert(!feed(48, 29.0, 11.6)); // display stalls
    assert(!feed(48, 24.0, 18.0, false)); // cool, suspended or ineligible
    assert(!feed(23, 20.71, 17.14));
    assert(feed(1, 20.71, 17.14) == 1);
    assert(!feed(12, 19.86, 15.64));
    assert(!feed(1, 16.6, 15.0, false)); // pause or phase change
    assert(!feed(12, 19.86, 15.64));
    assert(!feed(1, 129.9, 17.2)); // a long gap starts a fresh sample
    assert(!feed(12, 19.86, 15.64));
    assert(!feed(1, 20.0, 0.0));
    for (unsigned i = 0; i < 6; ++i)
    {
        assert(!feed(3, 25.0, 18.0));
        assert(!feed(9, 16.6, 16.5));
    }
    // Adjacent timing samples need not be from the same frame.
    for (int i = 0; i < 24; ++i)
        assert(pressure.observe(true, i % 3 ? 16.67 : 23.0, i % 2 ? 16 : 14) == (i == 23));

    // Keep the normal direct path outside Titan. Brightness adjustments and
    // letterboxing continue to request their existing intermediate.
    static_assert(!needsIntermediate(false, false));
    static_assert(needsIntermediate(true, false));
    static_assert(needsIntermediate(false, true));
    static_assert(needsIntermediate(true, true));

    struct Target {} drawable, intermediate, placeholder;
    const Target* missing = nullptr;
    for (auto width : {2796u, 2293u, 1280u})
    {
        const unsigned height = width == 1280 ? 720 : 1290;
        assert(attackSource(&drawable, missing, width, height, 0, 0) == nullptr);
        assert(attackSource(&drawable, &intermediate, width, height, width, height) == nullptr);
        assert(attackSource(&placeholder, &intermediate, width, height, width, height) == nullptr);
        assert(attackSource(&intermediate, &intermediate, width, height, width, height) == &intermediate);
        assert(attackSource(&intermediate, &intermediate, width, height, width+1, height) == nullptr);
        assert(attackSource(&intermediate, &intermediate, width, height, width, height+1) == nullptr);
        assert(attackSource(&intermediate, &intermediate, width, 0, width, 0) == nullptr);
        assert(attackSource(missing, missing, width, height, width, height) == nullptr);
    }
}
