#include "dragoon_fight.h"
#include "phoenix_battle.h"
#include <cassert>
#include <cmath>
#include <cstdio>

// Drive the real rush, knockdown and return to play around the old HP
// boundaries. The setup varies only the accumulated normal damage.
static void trial(unsigned route, int spent)
{
    using namespace Phoenix;
    Fight f;
    f.startTrial(route);
    f.tick = 500;
    f.enter(Phase::Collapse);
    f.sonic = f.bird + Vec{0, 0, 8};
    if (f.cityTrial) f.cityBegin(Fight::Move::Dizzy);
    f.normalHit(spent);
    f.charges = 3;
    const float start = f.bossHealth();
    Pad p{};
    p.held = p.tap = Triangle;
    f.combo(p);
    assert(f.phase == Phase::Rush && f.bossHealth() == start);
    for (int j = 0; j < 600 && f.phase == Phase::Rush; ++j)
    {
        const float before = f.bossHealth();
        assert(!f.finishTime && before >= 1);
        f.advance({});
        assert(f.bossHealth() <= before + .001f);
    }
    const int remaining = 300 - spent - 58;
    const float target = remaining > 0 ? std::max(1.f, remaining / 3.f) : 0.f;
    if (std::abs(f.bossHealth() - target) > .001f)
        std::fprintf(stderr, "route %u after %d normal units, expected %.4f got %.4f\n",
                     route, spent, target, f.bossHealth());
    assert(f.phase == Phase::Down && std::abs(f.bossHealth() - target) < .001f);
    assert(bool(f.finishTime) == (target == 0));
    for (int j = 0; j < 600 && f.phase == Phase::Down; ++j)
    {
        f.advance({});
        assert(std::abs(f.bossHealth() - target) < .001f);
    }
    if (!target) assert(f.phase == Phase::Results);
    else
    {
        assert(!f.charges && !f.finishTime && !f.whiteout() && !f.finisher());
        f.normalHit(4);
        assert(std::abs(f.bossHealth() - std::max(1.f,target-4.f/3)) < .001f);
    }
}

static void barrage(int hp)
{
    using namespace Dragoon;
    Fight f;
    f.phase = Phase::Stalled;
    f.malfunction = true;
    f.tick = 500;
    f.charges = 3;
    f.player = f.boss;
    f.roundDamage = Fight::BossHP - hp;
    f.enter(Phase::Storm);
    assert(f.phase == Phase::Storm && f.bossPoints() == hp);
    int punches = 0;
    for (int j = 0; j < 600 && f.phase == Phase::Storm; ++j)
    {
        f.step({});
        punches += f.cue == Cue::Punch;
        const int expected = std::max(punches == 64 ? 0 : 1, hp - 23 * punches);
        assert(f.bossPoints() == expected);
    }
    assert(punches == 64 && f.finishing() == (hp <= 1472));
    assert(f.phase == (hp <= 1472 ? Phase::Launch : Phase::Knockback));
}

static void healedMaster()
{
    using namespace Phoenix;
    Fight f;
    f.startTrial(4);
    f.tick = 500;
    f.normalHit(180);
    assert(f.bossHealth() == 40);
    for (int expected : {46, 49, 49})
    {
        f.cityBegin(Fight::Move::Heal);
        f.city.t = 93;
        f.mageCycle();
        assert(f.bossHealth() == expected);
    }
    f.enter(Phase::Rush);
    f.enter(Phase::Down);
    assert(!f.finishTime && f.remainingUnits() == 147 - 58);
    f.settleDamage();
    assert(std::abs(f.bossHealth() - 89.f / 3) < .001f);
}

int main()
{
    healedMaster();
    for (unsigned route : {1u, 0u, 2u, 4u, 8u})
        for (int damage : {18, 42, 55, 99, 100, 101, 142, 149, 199, 200, 201, 240, 241, 242, 243, 297, 300})
            trial(route, damage);
    for (int hp : {9600, 9024, 7872, 6401, 6400, 6399, 3201, 3200, 3199, 1473, 1472, 1471, 64, 63, 2, 1})
        barrage(hp);
    std::puts("Triangle power, nonlethal recovery and last-contact KO checks passed.");
}
