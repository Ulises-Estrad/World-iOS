#include "day_checkpoint.h"
#include <cassert>

struct Member
{
    unsigned char prefix[0x5c]{};
    std::uint32_t clock{};
    struct {
        unsigned EnemyScore, TrickScore, PointMarkerCount;
        float PointMarkerRecordSpeed;
    } m_ScoreInfo{};
};

int main()
{
    using namespace DayCheckpoint;
    Member m{};
    begin(true, true);
    assert(active && eggmanland);
    clear();
    assert(eggmanland);
    begin(false, true);
    assert(!active && !eggmanland);
    begin(true);
    assert(!eggmanland);
    m.clock = 300;
    m.m_ScoreInfo = {300, 400, 1, 2.f};
    restore(m);
    assert(!m.clock && !m.m_ScoreInfo.EnemyScore && !m.m_ScoreInfo.TrickScore);
    // The initial Ready animation runs its normal clock.
    m.clock = 45;
    update(m, true);
    update(m, false);
    assert(m.clock == 45 && !waitingForPlay);
    // A death before the first marker resumes from zero.
    restore(m);
    for (int i = 0; i < 120; ++i)
    {
        m.clock = 1;
        update(m, true);
        assert(m.clock == 0);
    }
    m.clock = 1;
    update(m, false);
    assert(!m.clock && !waitingForPlay);
    m.clock = 2;
    update(m, false);
    assert(m.clock == 2);
    m.clock = 0x546d8241;
    m.m_ScoreInfo = {1250, 500, 0, 0.f};
    capture(m);
    m.m_ScoreInfo = {5000, 900, 1, 14.177f};
    settleMarker(m);
    for (int i = 0; i < 2; ++i)
    {
        m.m_ScoreInfo = {8000, 9999, 4, 94.f};
        m.clock = 0x87654321;
        settleMarker(m);
        restore(m);
        assert(m.clock == 0x546d8241);
        assert(m.m_ScoreInfo.EnemyScore == 1250 && m.m_ScoreInfo.TrickScore == 500);
        assert(m.m_ScoreInfo.PointMarkerCount == 1 && m.m_ScoreInfo.PointMarkerRecordSpeed == 14.177f);
        m.m_ScoreInfo.EnemyScore += 50;
        for (int j = 0; j < i * 350; ++j)
        {
            m.clock += 1;
            update(m, true);
            assert(m.clock == 0x546d8241);
        }
        m.clock = 0x4321;
        update(m, false);
        assert(m.clock == 0x546d8241 && m.m_ScoreInfo.EnemyScore == 1300);
        ++m.clock;
        update(m, false);
        assert(m.clock == 0x546d8242);
    }
    m.m_ScoreInfo = {2500, 1200, 2, 40.f};
    m.clock = 0x12345678;
    capture(m);
    settleMarker(m);
    m = {};
    restore(m);
    assert(m.clock == 0x12345678 && m.m_ScoreInfo.TrickScore == 1200);
    clear();
    assert(!waitingForPlay && !hasPlayed);
    restore(m);
    assert(!m.clock && !m.m_ScoreInfo.EnemyScore && !m.m_ScoreInfo.PointMarkerCount);
    capture(m);
    begin(false);
    assert(!active && !pendingMarker && !waitingForPlay && !hasPlayed);
    m.clock = 987;
    update(m, true);
    assert(m.clock == 987);
}
