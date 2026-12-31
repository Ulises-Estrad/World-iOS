#include "titan_metal.h"
#include <cassert>
#include <initializer_list>

int main()
{
    using namespace TitanMetal;
    ShieldBlurBudget budget;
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
