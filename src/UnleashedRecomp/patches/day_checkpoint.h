#pragma once

#include <cstdint>
#include <cstring>

// Both hooks and the map selection run on the game thread. Never retain a
// game-document pointer across death, a retry load or a return to the map.
namespace DayCheckpoint
{
struct Snapshot
{
    std::uint32_t enemy{}, tricks{}, markers{};
    float speed{};
    // Big-endian stage seconds at CGameDocument::CMember + 0x5c. Carry
    // the raw bits so the HUD and Results recover the same fractional time.
    std::uint32_t clockBits{};
};
inline bool active{};
inline bool eggmanland{};
inline Snapshot saved{};
inline bool pendingMarker{};
inline bool waitingForPlay{};
inline bool hasPlayed{};

inline void clear()
{
    saved = {};
    pendingMarker = waitingForPlay = hasPlayed = false;
}
inline void begin(bool dayStage, bool coaster = false)
{
    eggmanland = dayStage && coaster;
    active = dayStage;
    clear();
}

template<class Member> void capture(const Member& member)
{
    const auto& score = member.m_ScoreInfo;
    waitingForPlay = false;
    hasPlayed = true;
    pendingMarker = true;
    saved.enemy = score.EnemyScore;
    saved.tricks = score.TrickScore;
    saved.markers = score.PointMarkerCount;
    saved.speed = score.PointMarkerRecordSpeed;
    std::memcpy(&saved.clockBits, reinterpret_cast<const unsigned char*>(&member) + 0x5c, 4);
}

// The engine posts the marker-speed message after the activation hook.
// Settle its two counters before the next frame can add more player points.
template<class Member> void settleMarker(const Member& member)
{
    if (!pendingMarker) return;
    saved.speed = member.m_ScoreInfo.PointMarkerRecordSpeed;
    saved.markers = member.m_ScoreInfo.PointMarkerCount;
    pendingMarker = false;
}

template<class Member> void restore(Member& member)
{
    pendingMarker = false;
    waitingForPlay = active;
    auto& score = member.m_ScoreInfo;
    score.EnemyScore = saved.enemy;
    score.TrickScore = saved.tricks;
    score.PointMarkerCount = saved.markers;
    score.PointMarkerRecordSpeed = saved.speed;
    std::memcpy(reinterpret_cast<unsigned char*>(&member) + 0x5c, &saved.clockBits, 4);
}

// A respawn resumes the guest stage clock while Now Loading still covers
// the screen. Hold only that clock through the first uncovered update.
// The initial load and an explicit Restart retain the native Ready timing.
template<class Member> void update(Member& member, bool loading)
{
    settleMarker(member);
    if (!waitingForPlay) return;
    if (hasPlayed)
        std::memcpy(reinterpret_cast<unsigned char*>(&member) + 0x5c, &saved.clockBits, 4);
    if (!loading)
    {
        waitingForPlay = false;
        hasPlayed = true;
    }
}
}
