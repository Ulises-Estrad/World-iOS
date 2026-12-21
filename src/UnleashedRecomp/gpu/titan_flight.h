#pragma once
#include <algorithm>
#include <cmath>
#include <atomic>
#include <chrono>
#include <cstdint>

// Shared by the Super Sonic encounters. Keep these channels on the 60 Hz
// combat clock. The rig evaluates each layer only when a frame is rendered.
namespace TitanFlight
{
inline constexpr float Cruise = .176f, Boost = .569f;
inline constexpr float Acceleration = .21f;
inline constexpr unsigned CrossButton=1, CircleButton=2, TriangleButton=4, GuardButton=8, BoostButton=16, Recenter=32;
inline constexpr unsigned MeleeButtons=CrossButton|CircleButton;
// From the first actionable stun tick through the last Triangle input.
inline constexpr int OpeningTicks = 10 * 60;

// Super Sonic's D21 attack clock. All encounters feed the same inputs and
// report contacts from their own collision tests. Starting a move never
// depends on distance. One complete XXO has two fist and two slash contacts.
struct Combat
{
    static constexpr int PunchFrames=16, KickStart=2*PunchFrames, SpinFrames=48, RecoveryFrames=10;
    static constexpr int Recovery=KickStart+SpinFrames, ComboFrames=Recovery+RecoveryFrames;
    static constexpr int Required=3, LinkLimit=26;
    static constexpr int ParryTicks=15, SwatFrames=24, GuardCooldown=25, GuardRecovery=SwatFrames/2;
    static constexpr int Contact[4]={6,20,49,61};
    enum Action { None, Left, Right, Kick, Finish };

    int pose=-1, charges=0, links=0, queued=0, wait=0;
    int trailStarts[3]={-1,-1,-1};
    int releasing=-1, releaseTicks=0;
    unsigned landedBeats=0;
    bool pendingFinish=false;
    unsigned inputs[3]{};

    bool spinning() const { return pose>=KickStart && pose<Recovery; }
    bool charged() const { return charges==Required; }
    int contactIndex() const
    {
        for (int i=0;i<4;++i)
            if (pose==Contact[i]) return i;
        return -1;
    }
    // Multiple rays in one jab still represent one contact. Never splice
    // two failed strings together or count an unlinked Circle as XXO.
    bool connect(int beat)
    {
        if (beat<0 || beat>=4 || (landedBeats & (1u<<beat))) return false;
        landedBeats |= 1u<<beat;
        if (landedBeats!=15 || charged()) return false;
        ++charges;
        return true;
    }
    void clearCombo(bool unwind=true)
    {
        if (unwind && pose>=0 && pose<ComboFrames)
        {
            releasing=pose;
            releaseTicks=std::min(6,ComboFrames-pose);
        }
        else if (!unwind) releaseTicks=0;
        pose=-1;
        links=queued=wait=0;
        pendingFinish=false;
    }
    // Check both at input polling (which can run faster than 60 Hz)
    // and at simulation time. Releasing boost never replays a held tap.
    static unsigned filter(unsigned edges,unsigned held)
    {
        return held & BoostButton ? edges & ~(MeleeButtons|TriangleButton) : edges;
    }
    void cancelAttack()
    {
        clearCombo(false);
        landedBeats=0;
        for (auto &start:trailStarts) start=-1;
    }
    bool suppress(unsigned held)
    {
        if (!(held & BoostButton)) return false;
        cancelAttack();
        return true;
    }
    void loseCharge()
    {
        charges=0;
        cancelAttack();
    }
    // Encounters decide which threats are guardable. Sonic owns the
    // input, recovery and animation time regardless of the opponent.
    bool beginGuard(unsigned edges,int &window,int &cooldown,int &animation)
    {
        if (!(edges & GuardButton) || cooldown) return false;
        clearCombo(false);
        window=ParryTicks;
        cooldown=GuardCooldown;
        animation=SwatFrames;
        return true;
    }
    static bool recovering(int guardPose) { return guardPose>GuardRecovery; }

    // Capture edges even during hit stop. O may start a spin directly.
    // The next X can be buffered during recovery, never during a spin.
    void record(unsigned edges, unsigned held=0)
    {
        if (suppress(held)) return;
        if ((edges & TriangleButton) && (charged() || (spinning() && charges==Required-1 &&
            pose>=Contact[2] && (landedBeats & 7)==7))) pendingFinish=true;
        unsigned button=edges & MeleeButtons;
        if (!button || button==MeleeButtons || spinning() || queued>=3) return;
        if (queued && inputs[queued-1]==CircleButton) return;
        int prefix=(pose>=Recovery ? 0 : links)+queued;
        if (button==CrossButton && prefix>=2) return;
        inputs[queued++]=button;
    }
    Action advanceCombat(int tick,bool canFinish,int guardPose=0)
    {
        // Guard recovery may buffer an entire tapped string, but cannot
        // project a hit or truncate the swat before its release frame.
        if (recovering(guardPose)) return None;
        if (releaseTicks) --releaseTicks;
        if (pose>=0)
        {
            if (links<3 && pose==links*PunchFrames-1)
            {
                if (++wait>LinkLimit && !queued) clearCombo();
            }
            else if (++pose>=ComboFrames)
            {
                pose=-1;
                links=0;
            }
        }
        // The entire last revolution is visible. The first recovery
        // sample can be canceled even if Triangle was pressed earlier.
        if (pendingFinish && !spinning())
        {
            pendingFinish=false;
            if (charged() && canFinish)
            {
                clearCombo(false);
                return Finish;
            }
        }
        if (!queued || (pose>=0 && (links>=3 || pose!=links*PunchFrames-1 || !wait)))
            return None;
        unsigned key=inputs[0];
        for (int i=1;i<queued;++i) inputs[i-1]=inputs[i];
        --queued;
        if (pose<0)
        {
            landedBeats=0;
            trailStarts[0]=trailStarts[1]=trailStarts[2]=-1;
        }
        links=key==CircleButton ? 3 : links+1;
        wait=releaseTicks=0;
        pose=(links-1)*PunchFrames;
        trailStarts[links-1]=tick;
        return static_cast<Action>(links);
    }
};

// Draw only on attack entry. The state is part of the simulation snapshot,
// so a render, a pause or a second query cannot change a committed impact.
struct AttackTiming
{
    uint32_t state = 0x5ca17e31u;

    // Seed a live attempt once. Standalone simulations can specify a seed
    // directly to reproduce an exact sequence of controller inputs.
    static AttackTiming fresh()
    {
        static std::atomic<uint32_t> run{0};
        const auto now = uint64_t(std::chrono::steady_clock::now().time_since_epoch().count());
        return {uint32_t(now ^ (now >> 32)) ^ run.fetch_add(0x9e3779b9u, std::memory_order_relaxed)};
    }

    // Sample an integer interval, excluding near-repeats of the previous
    // windup. All callers leave at least two possible values.
    int pick(int lo, int hi, int previous = -1000, int spacing = 7)
    {
        const int left = std::clamp(previous-spacing+1,lo,hi+1);
        const int right = std::clamp(previous+spacing,lo,hi+1);
        const int count = hi-lo+1-(right-left);
        state = state*1664525u + 1013904223u;
        int value = lo + int((uint64_t(state)*count)>>32);
        return value < left ? value : value + right-left;
    }
};

// Keep one simulation step per 60 Hz refresh when the CPU wakes a few
// milliseconds early or late. Only the threshold changes. The clock still
// debits one full tick and carries all remaining time to the next refresh.
struct StepWindow
{
    static constexpr double Tick = 1.0 / 60.0;
    double margin;
    // Cover the half-tick boundary on a late 60 Hz present. A single
    // ~25 ms interval could otherwise make the next pose disappear.
    // A full double interval still catches up immediately.
    constexpr explicit StepWindow(double elapsed)
        : margin(elapsed >= .55 * Tick && elapsed <= 1.55 * Tick ? .35 * Tick : 0.) {}
    constexpr double first() const { return Tick - margin; }
    constexpr double next() const { return Tick + margin; }
};

inline float speed(float boost)
{
    return std::lerp(Cruise, Boost, boost);
}

inline float readyGlow(float gold, bool ready)
{
    return gold + ((ready ? 1.f : 0.f) - gold) * .17f;
}

inline void stick(float &x, float &y)
{
    float n = std::hypot(x, y);
    float m = std::clamp((n - .145f) / .855f, 0.f, 1.f) / std::max(.001f, n);
    x *= m;
    y *= m;
}
// Perfect Dark Gaia's manual view. The caller applies the radial dead
// zone once before integrating the two angular velocities at 60 Hz.
inline void steer(float x, float y, float &yaw, float &pitch, float &turn, float &tilt)
{
    turn += (x * (.014f + .043f * std::abs(x)) - turn) * .29f;
    tilt += (y * (.011f + .030f * std::abs(y)) - tilt) * .29f;
    yaw -= turn;
    pitch = std::clamp(pitch + tilt, -1.545f, 1.545f);
}
inline void rotate(float rx, float ry, float &turn, float &tilt, float &angle, float &pitch)
{
    stick(rx, ry);
    steer(rx, ry, angle, pitch, turn, tilt);
}
inline void turn(int t, float yaw, float elevation, float planar, float &flightYaw, float &flightPitch)
{
    if (t <= 1)
        flightYaw = yaw;
    else if (planar > .05f)
        flightYaw += std::clamp(std::remainder(yaw - flightYaw, 6.28318530718f), -.13f, .13f);
    flightPitch = t <= 1 ? elevation : flightPitch + std::clamp(elevation - flightPitch, -.105f, .105f);
}
inline void weights(float x, float y, float z, float &lean, float &ascend, float &thrust)
{
    lean += std::clamp((x - lean) * .17f, -.115f, .115f);
    ascend += (y - ascend) * .15f;
    thrust += std::clamp((z - thrust) * .17f, -.125f, .125f);
}
inline void boost(bool fast, float &value)
{
    value += ((fast ? 1.f : 0.f) - value) * .18f;
}
} // namespace TitanFlight
