#pragma once
#include "titan_voice.h"
#include "super_impact.h"
#include "titan_flight.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <vector>

namespace Phoenix
{
constexpr float Pi = 3.14159265f;
inline float sat(float x)
{
    return std::clamp(x, 0.f, 1.f);
}
inline float ease(float x)
{
    x = sat(x);
    return x * x * (3 - 2 * x);
}
struct Vec
{
    float x = 0, y = 0, z = 0;
    Vec operator+(Vec b) const
    {
        return {x + b.x, y + b.y, z + b.z};
    }
    Vec operator-(Vec b) const
    {
        return {x - b.x, y - b.y, z - b.z};
    }
    Vec operator-() const
    {
        return {-x, -y, -z};
    }
    Vec operator*(float f) const
    {
        return {x * f, y * f, z * f};
    }
    Vec &operator+=(Vec b)
    {
        return *this = *this + b;
    }
};
constexpr Vec Y{0, 1, 0}, Z{0, 0, 1};
inline float dot(Vec a, Vec b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline Vec cross(Vec a, Vec b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float len(Vec v)
{
    return std::sqrt(dot(v, v));
}
inline Vec unit(Vec v, Vec fallback = Z)
{
    float l = len(v);
    return l > .0001f ? v * (1 / l) : fallback;
}
inline Vec flat(Vec v)
{
    return {v.x, 0, v.z};
}
inline Vec lerp(Vec a, Vec b, float t)
{
    return a + (b - a) * sat(t);
}
inline Vec radial(float angle)
{
    return {std::sin(angle), 0, std::cos(angle)};
}
inline bool swept(Vec a, Vec b, float radius)
{
    Vec d = b - a;
    return len(a + d * sat(-dot(a, d) / std::max(.00001f, dot(d, d)))) <= radius;
}
inline Vec limit(Vec p, float radius = 60.f)
{
    float r = len(flat(p));
    return flat(p) * std::min(1.f, radius / std::max(r, .01f)) + Y * std::clamp(p.y, 4.5f, 32.f);
}

// Index the solid Chun-Nan triangles once, before their CPU vertex buffers
// are released. Projectiles can fly beyond Sonic's movement boundary.
class ArenaCollision
{
    struct Triangle
    {
        Vec origin, ab, ac, lower, upper;
        bool outside(Vec lo, Vec hi) const {
            return lower.y>hi.y || upper.y<lo.y || lower.x>hi.x || upper.x<lo.x || lower.z>hi.z || upper.z<lo.z;
        }
    };
    static constexpr int Cells = 48;
    std::vector<Triangle> triangles;
    std::vector<std::vector<uint32_t>> grid{Cells * Cells};
    static int cell(float x)
    {
        return std::clamp(int(std::floor(x / 12.f)) + Cells / 2, 0, Cells - 1);
    }

  public:
    static constexpr size_t TowerCount = 3;
    std::array<Vec, TowerCount> towers{};
    // Tower bodies follow the permanent faces in the index. Broken
    // sections fall away from the arena before the next volley starts.
    size_t permanent = ~size_t(0);
    void beginTowers()
    {
        permanent = triangles.size();
    }
    void add(Vec a, Vec b, Vec c)
    {
        uint32_t index = uint32_t(triangles.size());
        triangles.push_back({a, b - a, c - a,
            {std::min({a.x,b.x,c.x}),std::min({a.y,b.y,c.y}),std::min({a.z,b.z,c.z})},
            {std::max({a.x,b.x,c.x}),std::max({a.y,b.y,c.y}),std::max({a.z,b.z,c.z})}});
        for (int z = cell(std::min({a.z, b.z, c.z})); z <= cell(std::max({a.z, b.z, c.z})); ++z)
            for (int x = cell(std::min({a.x, b.x, c.x})); x <= cell(std::max({a.x, b.x, c.x})); ++x)
                grid[z * Cells + x].push_back(index);
    }
    // The footprint is small enough for foliage to fall between individual
    // rays. Clip every nearby triangle to the landing square, including
    // leaves and stair edges, and keep the highest point inside the square.
    float surfaceTop(Vec at, float radius, float ceiling = 2.f) const
    {
        float top = -2;
        for (int z = cell(at.z - radius); z <= cell(at.z + radius); ++z)
            for (int x = cell(at.x - radius); x <= cell(at.x + radius); ++x)
                for (auto i : grid[z * Cells + x])
                {
                    auto &tri = triangles[i];
                    Vec a = tri.origin, b = a + tri.ab, c = a + tri.ac;
                    if (std::max({a.y, b.y, c.y}) <= top || std::min({a.y, b.y, c.y}) > ceiling)
                        continue;
                    std::array<Vec, 8> polygon{a, b, c}, clipped;
                    int n = 3;
                    for (Vec plane : {Vec{1, 0, 0}, Vec{-1, 0, 0}, Z, -Z})
                    {
                        if (!n)
                            break;
                        int m = 0;
                        Vec prev = polygon[n - 1];
                        float d = dot(prev - at, plane) - radius;
                        for (int j = 0; j < n; ++j)
                        {
                            Vec p = polygon[j];
                            float e = dot(p - at, plane) - radius;
                            if ((d > 0) != (e > 0))
                                clipped[m++] = lerp(prev, p, d / (d - e));
                            if (e <= 0)
                                clipped[m++] = p;
                            prev = p;
                            d = e;
                        }
                        n = m;
                        std::copy_n(clipped.begin(), n, polygon.begin());
                    }
                    for (int j = 0; j < n; ++j)
                        top = std::max(top, polygon[j].y);
                }
        return top;
    }
    // Test both faces and choose the first surface crossed by the moving tip.
    // Sweep an upright box through the indexed triangle soup. Work in the
    // local frame of the wall. Ranges along each separating axis are linear
    // in time, including the nine edge cross products. Both faces are solid.
    // This catches thin posts, stair lips and grazing a corner between ticks.
    float boxEntry(Vec from, Vec to, Vec forward, Vec lo, Vec hi) const
    {
        const Vec right = cross(Y,forward);
        const Vec offset = (lo+hi)*.5f, half = (hi-lo)*.5f;
        Vec start = from + right*offset.x + Y*offset.y + forward*offset.z;
        Vec step = to-from;
        Vec extent{std::abs(right.x)*half.x+std::abs(forward.x)*half.z,half.y,
                   std::abs(right.z)*half.x+std::abs(forward.z)*half.z};
        const Vec lower = start-extent+Vec{std::min(step.x,0.f),std::min(step.y,0.f),std::min(step.z,0.f)};
        const Vec upper = start+extent+Vec{std::max(step.x,0.f),std::max(step.y,0.f),std::max(step.z,0.f)};
        auto local = [&](Vec u){return Vec{dot(u,right),u.y,dot(u,forward)};};
        const Vec velocity=local(step);
        float first=2.f;
        for(int z=cell(lower.z); z<=cell(upper.z); ++z)
        for(int x=cell(lower.x); x<=cell(upper.x); ++x)
        for(auto index:grid[z*Cells+x]){
            const auto &tri=triangles[index];
            if(tri.outside(lower,upper))continue;
            Vec p=local(tri.origin-start),q=p+local(tri.ab),r=p+local(tri.ac);
            float enter=0,leave=std::min(first,1.f);
            auto separate=[&](Vec n){
                float width=std::abs(n.x)*half.x+std::abs(n.y)*half.y+std::abs(n.z)*half.z;
                float pa=dot(n,p),pb=dot(n,q),pc=dot(n,r);
                float l=std::min({pa,pb,pc})-width, h=std::max({pa,pb,pc})+width;
                float speed=dot(n,velocity);
                if(std::abs(speed)<1.e-8f)return l>1.e-7f||h< -1.e-7f;
                float nearTime=l/speed,farTime=h/speed;
                enter=std::max(enter,std::min(nearTime,farTime));
                leave=std::min(leave,std::max(nearTime,farTime));
                return enter>leave;
            };
            constexpr Vec X{1,0,0};
            if(separate(X)||separate(Y)||separate(Z)||separate(cross(q-p,r-p)))continue;
            auto apart=[&](Vec e){
                return separate(cross(X,e))||separate(cross(Y,e))||separate(cross(Z,e));
            };
            if(apart(q-p)||apart(r-q)||apart(p-r))continue;
            first=std::min(first,enter);
            if(first==0)return 0;
        }
        return first;
    }

    float contact(Vec a, Vec b, bool intact = true, Vec *normal = nullptr) const
    {
        Vec d = b - a;
        const Vec lo{std::min(a.x,b.x),std::min(a.y,b.y),std::min(a.z,b.z)};
        const Vec hi{std::max(a.x,b.x),std::max(a.y,b.y),std::max(a.z,b.z)};
        float first = 2.f;
        for (int z = cell(std::min(a.z, b.z)); z <= cell(std::max(a.z, b.z)); ++z)
            for (int x = cell(std::min(a.x, b.x)); x <= cell(std::max(a.x, b.x)); ++x)
                for (auto index : grid[z * Cells + x])
                {
                    if (!intact && index >= permanent)
                        continue;
                    const auto &tri = triangles[index];
                    if(tri.outside(lo,hi))continue;
                    Vec p = cross(d, tri.ac);
                    float det = dot(tri.ab, p);
                    if (std::abs(det) < 1e-7f)
                        continue;
                    Vec v = a - tri.origin;
                    float u = dot(v, p) / det;
                    if (u < 0 || u > 1)
                        continue;
                    Vec q = cross(v, tri.ab);
                    float w = dot(d, q) / det;
                    if (w < 0 || w + u > 1)
                        continue;
                    float t = dot(tri.ac, q) / det;
                    if (t >= 0 && t <= 1 && t < first) {
                        first=t;
                        if(normal) *normal=unit(cross(tri.ab,tri.ac),Y);
                    }
                }
        return first;
    }
};

enum class Phase
{
    Arrival,
    Ignite,
    Orbit,
    Bank,
    Dive,
    Turn,
    Recoil,
    Collapse,
    Exposed,
    Rush,
    Down,
    Fall,
    Results
};
enum Buttons : unsigned
{
    Cross = TitanFlight::CrossButton,
    Circle = TitanFlight::CircleButton,
    Triangle = TitanFlight::TriangleButton,
    Guard = TitanFlight::GuardButton,
    Boost = TitanFlight::BoostButton,
    Recenter = TitanFlight::Recenter,
    Blur = 128
};
struct Pad
{
    float x = 0, y = 0, yaw = 0, pitch = 0;
    unsigned held = 0, tap = 0;
    std::array<unsigned, 2> followUps{};
};
// Follow the Phoenix until the player steers. Once engaged the camera
// holds a world-space heading, independent of the next dive or flyby.
struct FlightView
{
    float yaw = 0, pitch = 0, turn = 0, tilt = 0, blend = 0;
    bool manual = false, centering = false;
    Vec velocity{};
    Vec forward() const
    {
        return -radial(yaw) * std::cos(pitch) + Y * std::sin(pitch);
    }
    Vec right() const
    {
        return {std::cos(yaw), 0, -std::sin(yaw)};
    }
    void update(Pad pad, Vec aim)
    {
        TitanFlight::stick(pad.yaw, pad.pitch);
        bool stick = pad.yaw != 0 || pad.pitch != 0;
        if ((pad.tap | pad.held) & Recenter)
        {
            manual = false;
            centering = true;
            turn = tilt = 0;
            velocity = {};
        }
        else if (!stick)
            centering = false;
        if (!manual && stick && !centering)
        {
            if (blend <= 0)
            {
                yaw = std::atan2(-aim.x, -aim.z);
                pitch = std::atan2(aim.y, std::hypot(aim.x, aim.z));
            }
            manual = true;
        }
        if (manual)
            TitanFlight::steer(pad.yaw, pad.pitch, yaw, pitch, turn, tilt);
        blend = sat(blend + (manual ? 1.f / 12 : -1.f / 18));
    }
};
struct Feather
{
    Vec p{}, velocity{};
    int age = -1, wing = 1;
    static constexpr int Fuse = 148;
    int fuse = Fuse;
    float speed = 1.f, turn = .08f, lead = 0, lateral = 0, lift = 0, seed = 0;
    enum class Kind
    {
        Flat,
        Corkscrew
    };
    Kind kind = Kind::Corkscrew;
    bool coasting = false;
    bool flatVane() const
    {
        return kind == Kind::Flat;
    }
    Vec across{}, right{}, bend{};
    // World-space samples for the tapered wake, independent of render rate.
    std::array<Vec, 19> path{};
    // Roll about a transported axis. Both the visible tip and collision
    // follow the helix, with a gentle ramp as it detaches from the wing.
    Vec spin() const
    {
        float angle =
            seed + wing * (age * (.345f + .054f * std::sin(seed)) + .24f * std::sin(seed + age * .13f));
        return right * std::cos(angle) + cross(unit(velocity), right) * std::sin(angle);
    }
    Vec position() const
    {
        if (flatVane())
            return p;
        return p + spin() * ((.52f + .09f * std::cos(seed)) * ease(age / 9.f));
    }
    Vec past(int ticks) const
    {
        return path[std::max(0, age - ticks) % path.size()];
    }
    Vec forward() const
    {
        return unit(past(0) - past(1), unit(velocity));
    }
    Vec tip() const
    {
        return position() + forward() * (flatVane() ? 1.20f : 1.95f);
    }
    void steer(Vec aim)
    {
        Vec forward = unit(velocity);
        Vec tangent = aim - forward * dot(aim, forward);
        float angle = std::atan2(len(tangent), dot(aim, forward));
        float step = std::min(angle * .19f, turn);
        Vec next = forward * std::cos(step) + unit(tangent, right) * std::sin(step);
        // Transport the feather's transverse axis through vertical turns.
        // The vane lags the shaft as the flight direction changes.
        right = unit(right - next * dot(right, next), right);
        bend = lerp(bend, forward - next, .32f);
        velocity = next * (speed * (.64f + .36f * ease(age / 23.f)));
    }
};
struct Effect
{
    enum Type
    {
        Hit,
        Parry,
        Detonate,
        Wave,
        Hurt,
        Flare,
        Landing
    };
    Type type = Hit;
    Vec p{};
    int tick = -100;
};
struct Sound
{
    std::string_view name;
    float level;
};

// One clock drives both the target and the articulated tired-flight pose.
// The stroke runs faster on the way down, with an uneven pause on recovery.
struct Hover
{
    float weight = 0, stroke = 0, effort = 0, lift = 0, roll = 0, pitch = 0, sway = 0;
    float nod = 0, neckSway = 0, tailLift = 0, tailSway = 0, lag = 0, flinch = 0, damageKey = 0;

    static Hover sample(int time, float weight, float sinceHit, float power)
    {
        Hover h;
        // An early hit can interrupt the burnout before the airborne
        // tired pose contributes any weight.
        h.flinch = power * ease((sinceHit + 1.f) / 4) * (1 - ease((sinceHit - 4.f) / 8));
        h.damageKey = std::min(42.f, sinceHit * 1.6f);
        if (weight <= 0)
            return h;
        float t = float(time);
        float breath = std::sin(t * .043f - 1.6f);
        float fatigue = std::sin(t * .022f + .9f);
        float beat = (t - 28) * (2 * Pi / 110) + .47f * std::sin(t * .027f);
        beat += .22f * std::sin(beat - 1.32f);
        // The original fly_tired_l_A cycle has 66 intervals at 30 Hz.
        float cycle = beat / (2 * Pi);
        h.weight = weight;
        h.stroke = (cycle - std::floor(cycle)) * 66;
        h.effort = .49f + .115f * std::cos(beat) + .085f * fatigue;
        h.lift = weight * (-(.71f + .14f * fatigue) * std::cos(beat - 1.16f) + .11f * breath -
                           .09f * std::sin(2 * beat));
        h.roll = weight * (.058f * std::sin(t * .031f) + .025f * std::sin(beat - .9f));
        h.pitch = weight * (-.081f + .054f * breath - .048f * std::cos(beat - 1.81f));
        h.sway = weight * (.38f * std::sin(t * .031f - 1) + .10f * std::sin(beat));
        h.nod = -.22f - .43f * std::cos(beat - 2.28f) + .18f * breath;
        h.neckSway = .23f * std::sin(t * .031f - 1.4f);
        h.tailLift = .46f + .38f * std::cos(beat - 2.24f) + .16f * std::sin(t * .047f);
        h.tailSway = .52f * std::sin(t * .031f - 2.1f);
        h.lag = .36f * std::sin(beat - .65f) + .20f * fatigue;
        return h;
    }
};

struct Fight : TitanFlight::Combat
{
    // The Phoenix entry spans 110 intervals at 30 Hz. Its name scene
    // runs at 60 Hz. Give the camera time to come back over Sonic's shoulder.
    static constexpr int IntroClip = 220, NameStart = 72, NameTime = 180, IntroTime = IntroClip + 36;
    // start_game holds the beak open on keys 50 to 55. The original
    // cry has a 100 ms intake before the first hard attack.
    static constexpr int Roar = 104, RoarLead = 6, PulseLife = 33;
    static constexpr std::array<int, 4> Pulses{0, 10, 21, 34};
    int roarAge() const
    {
        return phase == Phase::Arrival ? frame - Roar : -1;
    }
    static constexpr int Rounds = 3, Segment = 100;
    static constexpr int JabPower = 3, KickPower = 4;
    // Preserve the original open-target XXO x3 + Triangle total. Carry
    // any extra damage or missed power into the next attack cycle.
    static constexpr int TrianglePower = Segment - Required * (2 * JabPower + 2 * KickPower);
    static constexpr int ClimbOut = 58, BankTime = 36, Impact = 66, CameraLead = 19;
    static constexpr int IgniteTime = 84;
    static constexpr int Land = 54, RetryFade = Land + 34, RetryTime = RetryFade + 32;
    static constexpr int ComboEnd = ComboFrames;
    static constexpr int BurnoutTicks = TitanFlight::OpeningTicks, BodyDamage = 12;
    static constexpr float Entry = .68f;
    static constexpr int PassStart = 18, PassTicks = 9, Passes = 6, Climb = PassStart + PassTicks * Passes;
    static constexpr int Apex = Climb + 26, Strike = Apex + 12, Slam = Strike + 8;
    static constexpr int RiseStart = 42, Recover = RiseStart + 48, Knockout = 156;
    static constexpr float HoverClearance = 13.f;
    // Height of the Chun-Nan paving, medallion, recessed mosaic and its rim.
    // Bridge the sharp lip gradually so the primaries can settle across it.
    static float ground(Vec p)
    {
        float radius = len(flat(p));
        if (radius < 12)
            return .14f - .96f * ease((radius - 7.85f) / 4);
        if (radius < 17.6f)
            return -.82f;
        if (radius < 21.05f)
            return -.82f + .32f * ((radius - 17.6f) / 3.45f);
        if (radius < 23.72f)
            return -.50f + .64f * ((radius - 21.05f) / 2.67f);
        return radius < 34 ? .14f : .11f;
    }
    // Pick the closest heading that leaves room for a local approach near the
    // arena wall. Only the player's position and the shot direction can turn.
    static Vec approach(Vec at, Vec preferred, float distance, float boundary)
    {
        Vec dir = unit(flat(preferred));
        Vec offset = flat(at);
        float r = len(offset);
        if (r < .001f || len(offset + dir * distance) <= boundary)
            return dir;
        Vec out = offset * (1 / r), lateral = cross(Y, out);
        float c =
            std::clamp((boundary * boundary - r * r - distance * distance) / (2 * r * distance), -1.f, 1.f);
        float sign = dot(dir, lateral) < 0 ? -1.f : 1.f;
        return out * c + lateral * (sign * std::sqrt(std::max(0.f, 1 - c * c)));
    }
    static constexpr float Rim = 56.f, Reach = 15.f;
    Phase phase = Phase::Arrival;
    int frame = 0, tick = 0, finishTime = 0, round = 0, health = 100, dives = 0, guards = 0;
    float gold = 0;
    int comboDamage = 0, passHits = 0; // 100 damage units per health segment.
    bool timedRecovery = false;
    static constexpr int HurtTicks = 46, RecoilTime = 62, CollapseTime = 50;
    static constexpr int FlyPast = 54, Inverted = FlyPast + 50, TurnTime = Inverted + 36;
    // The glide clip places the head 5.4 metres ahead of the hip.
    static constexpr float Contact = 6.25f, Run = Contact + 108.f, LoopRadius = 22.f;
    int turnIn = 0;
    float bankSpeed = 0, extension = 0, extensionRate = 0;
    float airspeed = 0, airspeedAtContact = 0, featherPhase = 0;
    // History is advanced by the simulation, including when a draw is skipped.
    // A contact hold freezes both the player motion and the plumage.
    std::array<Vec, 16> airflow{};
    Vec previousHeading(int age) const
    {
        Vec direction = airflow[(tick - age) & 15];
        return dot(direction, direction) > .5f ? direction : look;
    }
    // The first expanding front fractures the towers. The second only
    // pushes the player. Use stage time so hit stops freeze the fragments.
    static constexpr float WaveSpeed = 3.45f;
    static constexpr int Burst = 6;
    int waveTick = -1, breakTick = -1;
    Vec waveOrigin{}, breakOrigin{};
    int waveAge() const
    {
        return waveTick < 0 ? -1 : tick - waveTick;
    }
    int towerAge(Vec center) const
    {
        return breakTick < 0
                   ? -1
                   : tick - breakTick - int(std::ceil(len(flat(center - breakOrigin)) / WaveSpeed));
    }
    int pushAge() const
    {
        return waveAge() - int(std::ceil(len(flat(heroStart - waveOrigin)) / WaveSpeed));
    }
    void spinWave(const ArenaCollision *arena)
    {
        if (frame == Burst)
        {
            waveTick = tick;
            waveOrigin = bird;
            if (breakTick < 0)
            {
                breakTick = tick;
                breakOrigin = waveOrigin;
            }
        }
        if (waveTick < 0 || frame < Burst)
            return;
        int age = pushAge();
        if (age >= 0 && age <= 35)
        {
            Vec before = sonic;
            // A short recoil with its own recovery. It costs no rings and
            // never changes guard timing, health or invulnerability.
            float t = sat(age / 18.f);
            float kick = 1 - (1 - t) * (1 - t) * (1 - t);
            float drift = ease((age - 18.f) / 17);
            Vec away = unit(flat(heroStart - waveOrigin), face);
            sonic = limit(heroStart + away * (4.2f * kick - .62f * drift) +
                          Y * (1.2f * kick * (1 - ease((age - 8.f) / 21))));
            travel = sonic - before;
        }
        if (age >= 0)
            heading = unit(bird - sonic);
        if (arena && breakTick == waveTick)
            for (Vec p : arena->towers)
                if (towerAge(p) == 0)
                {
                    // Adjacent arrivals share a single crack on this tick.
                    cue("bird/towerbreak", .4f);
                    break;
                }
    }
    int tiredStart = 0, staggerTick = -60;
    float staggerPower = 0, hoverHeight = HoverClearance;
    int boostStart = -1, boostEnd = -100, parrySide = 1, contactStop = 0, parried = 0;
    float ascend = 0, boostWeight = 0, flightYaw = 0, flightPitch = 0;
    int parry = 0, recover = 0, parryAnim = 0, invulnerable = 0, hurt = 0, hitFlash = 0;
    int voice = 0;
    bool boosted = false;
    bool queuedCross = false;
    bool liveFinish = false;
    float launchLift = 0;
    static bool canFight(Phase state)
    {
        return state == Phase::Orbit || state == Phase::Bank || state == Phase::Dive ||
               state == Phase::Turn || state == Phase::Collapse || state == Phase::Exposed;
    }
    FlightView view;
    float bank = 0, speed = 0, passSide = 1;
    Vec bird{0, 15.5f, 0}, sonic{0, 9, 28}, look = Z, heading = -Z, knock{}, start{}, origin{}, target{},
                                            axis = Z;
    Vec heroStart{}, side{}, face = Z;
    // Three complete volleys fit even if no feathers hit their target.
    std::array<Feather, 30> feathers{};
    Vec playerVelocity{};
    int lastExplosion = -100;
    std::array<Effect, 48> effects{};
    std::array<Sound, 12> sounds{};
    int effectIndex = 0, soundCount = 0;
    void cue(std::string_view name, float gain = .55f)
    {
        if (trial && name.starts_with("bird/") && name != "bird/towerbreak") return;
        if (soundCount < int(sounds.size()))
            sounds[soundCount++] = {name, gain};
    }
    SuperImpact::Pulse contactPulse;
    void landed(SuperImpact::Weight weight, int side, std::string_view sound, float gain)
    {
        contactPulse = {tick, weight, side};
        cue(sound, gain);
    }
    void fx(Effect::Type type, Vec pos)
    {
        effects[effectIndex++ % effects.size()] = {type, pos, tick};
    }
    float distance() const
    {
        return len(sonic - bird);
    }
    int nameFrame() const
    {
        int age = frame - (trial ? introDuration() - NameTime : NameStart);
        return phase == Phase::Arrival && age >= 0 && age < NameTime ? age : -1;
    }
    int remainingUnits() const { return (Rounds - round) * Segment - comboDamage; }
    bool finalRound() const
    {
        if (phase == Phase::Rush) return remainingUnits() <= TrianglePower;
        if (phase == Phase::Down || phase == Phase::Results) return finishTime != 0;
        return round == Rounds - 1;
    }
    int depletedSegments() const
    {
        return std::clamp(comboDamage / Segment, 0, Rounds - 1 - round);
    }
    void settleDamage()
    {
        // Change attack patterns only at a safe animation boundary.
        const int spent = depletedSegments();
        round += spent;
        comboDamage -= spent * Segment;
    }
    void normalHit(int power)
    {
        const int previous = depletedSegments();
        comboDamage += std::min(power, std::max(0, remainingUnits() - Rounds));
        if (previous != depletedSegments()) city.restored = 0;
    }
    float bossHealth() const
    {
        if (finishTime) return 0.f;
        const float passes = trial == 1 ? float(TitanBlows.size()) : float(Passes);
        // The passes animate the first half. Book the entire fixed amount
        // once, on entering Down. Only that last impact can take the last HP.
        const float preview = phase == Phase::Rush ? .5f * TrianglePower * passHits / passes : 0.f;
        return std::max(1.f, (remainingUnits() - preview) / Rounds);
    }
    float eyeClosure() const
    {
        if (phase != Phase::Down && phase != Phase::Results)
            return 0;
        const int age = slamAge();
        return ease((age + 1.f) / 9.f) * (1 - recovery(age));
    }
    float whiteout() const
    {
        // Show the crush and shockwave first. Finish the fade before the
        // director switches to the game's own rank presentation.
        if (!finishTime || (phase != Phase::Down && phase != Phase::Results))
            return 0;
        if (cityTrial) {
            // Keep the two-shot visible until the hands settle on the paving.
            // The fade still ends eleven ticks before the Results handoff.
            if (phase == Phase::Results) return 1.f;
            if (trial == 2) return ease((frame - 139.f) / 48.f);
            return ease((frame - 156.f) / 59.f);
        }
        if (trial == 1)
            return ease((slamAge() - 42.f) / (TitanEnd - 54));
        float hold = trial == 2 && phase == Phase::Down ? MotherHold : 0;
        return ease((slamAge() - hold - 64.f) / (Knockout - 78));
    }
    static float revealRank(float elapsed)
    {
        // Match the hold and reveal on the Dark Gaia result entrance.
        return 1 - ease((elapsed - .42f) / .83f);
    }
    bool lastParry() const
    {
        return dives == 3 && guards == 3;
    }
    bool vulnerable() const
    {
        return phase == Phase::Collapse || phase == Phase::Exposed;
    }
    bool flaming() const
    {
        return phase == Phase::Ignite || phase == Phase::Orbit || phase == Phase::Bank ||
               phase == Phase::Dive || phase == Phase::Turn || phase == Phase::Recoil;
    }
    float fireStrength() const
    {
        if (phase == Phase::Ignite)
            return ease(frame / 18.f);
        if (phase == Phase::Recoil)
            return 1 - ease((frame - 19.f) / (RecoilTime - 19));
        return flaming() ? 1.f : 0.f;
    }
    int untilDive() const
    {
        return phase == Phase::Dive ? diveTime() - frame : 1000;
    }
    // Use the same arc for the mesh and the reach check. A low swing
    // can miss the belly, while a player who climbed can still connect.
    float bodyLift() const
    {
        if (cityTrial || trial != 2 || phase != Phase::Orbit || nightMove() != NightMove::BodySlam)
            return 0;
        float u = sat((frame-32.f)/(BodyHit-32));
        return 108*u*(1-u);
    }
    Vec meleeTarget() const { return bird + Y*bodyLift(); }
    bool close() const
    {
        return len(sonic-meleeTarget()) <= (trial ? trialRadius()+5.5f : Reach);
    }
    Hover hover() const
    {
        float weight = phase == Phase::Collapse  ? ease((frame - 16.f) / 29)
                       : phase == Phase::Exposed ? 1.f
                       : phase == Phase::Rush    ? 1 - ease((frame - 8.f) / (Apex - 8.f))
                                                 : 0.f;
        // The six rapid passes are closer together than normal combo hits.
        float age = float(tick - staggerTick);
        if (phase == Phase::Rush && frame >= PassStart)
            age *= 1.5f;
        return Hover::sample(tick - tiredStart, weight, age,
                             staggerPower * (phase == Phase::Collapse ? 1.f : weight));
    }
    // Ease Sonic away from contact in an arc so the rim cannot push him
    // through the Phoenix. Keep the boss over the same patch of ground.
    void stepBack(float w, float distance, float level)
    {
        Vec from = unit(flat(heroStart - bird), unit(flat(face)));
        float yaw = std::atan2(dot(cross(from, axis), Y), dot(from, axis)) * w;
        Vec dir = from * std::cos(yaw) + cross(Y, from) * std::sin(yaw);
        float radius = len(flat(heroStart - bird));
        sonic = limit(flat(bird) + dir * (radius + (distance - radius) * w) +
                      Y * (heroStart.y + (level - heroStart.y) * w));
        look = unit(lerp(look, dir, w));
        heading = unit(bird - sonic, -dir);
    }
    TitanFlight::AttackTiming timing;
    int diveShift = 0, lastDive = -1000;
    int diveTime() const
    {
        return Impact - 6 * round + diveShift;
    }
    float orbitRate() const
    {
        return .017f + .0035f * round;
    }
    // One flight cycle has 54 source intervals. The sweep releases a pair
    // every three source keys, from the inner feathers toward the tips.
    int pairInterval() const
    {
        return 6 - round;
    }
    int wingPeriod() const
    {
        return 18 * pairInterval();
    }
    int volleys() const
    {
        return 4 + round;
    }
    int orbitTime() const
    {
        return volleys() * wingPeriod() + pairInterval();
    }
    float wingKey() const
    {
        // Lift the wings before the backward push. Reach the next upstroke
        // at orbit entry and keep the same clock until the glide takes over.
        if (phase == Phase::Ignite)
            return 162.f + (launchTime() - IgniteTime) * .75f;
        int elapsed = phase == Phase::Bank ? orbitTime() + frame : frame;
        return float(elapsed % wingPeriod()) * 3 / pairInterval();
    }
    float wingTilt() const
    {
        return .32f * ease(frame / 16.f);
    }
    float orbitHeight(float t) const
    {
        float beat = 2 * Pi * t / wingPeriod();
        return 29.f + 2 * round + 3.6f * std::sin(t * orbitRate() * 1.65f) - .68f * std::cos(beat - .78f);
    }
    float entrySpeed() const
    {
        return std::max(.46f, (distance() - Contact) * Entry / diveTime());
    }
    // Widen the orbit under power. Keep circling if Sonic is on this side
    // of the courtyard, then bank into the attack without a stationary pose.
    void bankIn()
    {
        if (!turnIn)
        {
            float u = ease(frame / float(ClimbOut));
            float yaw = std::atan2(origin.x, origin.z) + orbitRate() * frame;
            float radius = len(flat(start)) + (92 - len(flat(start))) * u;
            // At the near rim an orbit of fixed radius can bring the
            // Phoenix right back over Sonic. Continue spiralling outward.
            radius += 62 * ease((frame - ClimbOut) / 78.f);
            Vec out = radial(yaw);
            float lift = orbitHeight(float(orbitTime() + frame));
            Vec next = out * radius + Y * (lift + (54 - lift) * u);
            float follow = .23f + .77f * ease((frame - ClimbOut + 12.f) / 12);
            look = unit(lerp(look, unit(next - bird), follow));
            bankSpeed = frame <= ClimbOut ? 92 * orbitRate() : len(next - bird);
            bird = next;
            if (frame >= ClimbOut && distance() >= 94)
            {
                turnIn = frame;
                face = look;
            }
            return;
        }
        float u = ease((frame - turnIn) / float(BankTime));
        Vec to = unit(sonic - bird);
        Vec tangent = unit(flat(face));
        float yaw = std::atan2(dot(cross(tangent, to), Y), dot(tangent, to)) * u;
        float pitch =
            std::asin(std::clamp(face.y, -1.f, 1.f)) * (1 - u) + std::asin(std::clamp(to.y, -1.f, 1.f)) * u;
        look = (tangent * std::cos(yaw) + cross(Y, tangent) * std::sin(yaw)) * std::cos(pitch) +
               Y * std::sin(pitch);
        bird += look * (bankSpeed * (1 - u) + entrySpeed() * u);
        if (frame - turnIn >= BankTime)
            enter(Phase::Dive);
    }
    void turn(Vec travelStep)
    {
        float arcSpeed = Pi * LoopRadius / (Inverted - FlyPast);
        if (frame <= FlyPast)
        {
            // Carry the beak, then the hip, through the same point. Let the
            // outbound leg cross the arena rim and meet the loop tangentially.
            float u = frame / float(FlyPast);
            float s = Run * u +
                      u * (1 - u) *
                          ((airspeedAtContact * FlyPast - Run) * (1 - u) + (Run - arcSpeed * FlyPast) * u);
            float d = s - Contact;
            float pull = ease(d / 23.f);
            float rise = ease(d / (Run - Contact));
            // If Sonic boosts after the bird, carry the half-loop farther
            // out as well. Taper this correction before the pull-up.
            float chase = std::max(0.f, dot(travelStep, axis));
            extensionRate += (chase - extensionRate) * .18f;
            extension += 1.65f * extensionRate * ease((frame - 4.f) / 10) *
                         (1 - ease((frame - FlyPast + 12.f) / 12));
            Vec level = heroStart + axis * (d + extension) + Y * ((target.y - heroStart.y) * rise);
            bird = lerp(start + face * s, level, pull);
            bird.y = std::max(bird.y, start.y + (6.4f - start.y) * ease(frame / 4.f));
            float slope = (target.y - heroStart.y) * 6 * sat(d / (Run - Contact)) *
                          (1 - sat(d / (Run - Contact))) / (Run - Contact);
            look = unit(lerp(face, unit(axis + Y * slope), pull));
        }
        else if (frame <= Inverted)
        {
            float angle = Pi * (frame - FlyPast) / (Inverted - FlyPast);
            bird = target + axis * extension +
                   (axis * std::sin(angle) + Y * (1 - std::cos(angle))) * LoopRadius;
            look = axis * std::cos(angle) + Y * std::sin(angle);
        }
        else
        {
            // The wings roll while the beak turns down onto the next line.
            float u = (frame - Inverted) / float(TurnTime - Inverted);
            Vec aim = unit(sonic - bird, -axis);
            look = unit(lerp(-axis, aim, 1.f - (1 - u) * (1 - u) * (1 - u)));
            bird += look * (arcSpeed + (entrySpeed() - arcSpeed) * ease(u));
        }
        if (frame == FlyPast)
            cue("bird/flap1", .33f);
        if (frame >= TurnTime)
        {
            // A failed set rolls directly into the first dive of a fresh set.
            if (dives == 3)
                dives = guards = 0;
            enter(Phase::Dive);
        }
    }
    void enter(Phase next)
    {
        // Commit before banking so entry speed, camera and dive all use
        // the same time of arrival through the whole continuous approach.
        if (next == Phase::Bank || next == Phase::Turn)
        {
            const int base = Impact - 6 * round;
            lastDive = timing.pick(base-9,base+15,lastDive);
            diveShift = lastDive-base;
        }
        if (!cityTrial && trial && next == Phase::Orbit) scheduleNight();
        timedRecovery = next == Phase::Ignite && vulnerable();
        const bool follow = canFight(phase) && canFight(next);
        if (next == Phase::Rush)
        {
            // Commit spent segments only on a valid Triangle. This keeps a
            // current dive, parry and combo on their original animation clock.
            settleDamage();
            launchLift = bodyLift();
            liveFinish = !vulnerable();
            if (liveFinish)
            {
                hoverHeight = bird.y;
                tiredStart = tick;
                feathers = {};
                parry = parryAnim = 0;
            }
        }
        phase = next;
        frame = 0;
        start = bird;
        heroStart = sonic;
        if (!follow && next != Phase::Exposed)
            clearCombo();
        switch (next)
        {
        case Phase::Ignite:
            view = {};
            if (timedRecovery)
            {
                cue("bird/storm1", .51f);
                if (boosted)
                    boostEnd = tick;
                boosted = false;
            }
            passHits = charges = guards = dives = 0;
            playerVelocity = {};
            face = unit(flat(look));
            origin = -face;
            // Near a wall, turn the exit along the rim so the power stroke
            // still has room to carry the Phoenix away from its takeoff point.
            if (len(flat(start) - origin * Rim) < 36)
                origin = unit(origin + cross(Y, origin) * 1.3f);
            cue("bird/fire");
            cue("bird/barrier", .36f);
            fx(Effect::Flare, bird);
            break;
        case Phase::Orbit:
            origin = unit(flat(bird), -Z);
            break;
        case Phase::Bank:
            turnIn = 0;
            origin = unit(flat(bird), -Z);
            break;
        case Phase::Dive:
            cue("bird/attack", .72f);
            cue("bird/glide", .4f);
            break;
        case Phase::Turn: {
            face = look;
            axis = unit(flat(face));
            side = cross(Y, axis);
            target = heroStart + axis * (Run - Contact) + Y * 7.f;
            extension = extensionRate = 0;
            airspeedAtContact = std::clamp(airspeed + .14f, 1.25f, 2.85f);
            break;
        }
        case Phase::Recoil:
            queuedCross = false;
            view.velocity = {};
            face = unit(flat(look));
            target = limit(bird - face * 3.9f, std::max(65.f, len(flat(bird)) + 1.4f));
            target.y = std::max(HoverClearance, bird.y);
            axis = approach(target, face, 10, 59);
            cue("bird/damage2", .74f);
            break;
        case Phase::Collapse:
            // Parrying opens the target without spending earned charges.
            tiredStart = tick;
            staggerPower = 0;
            feathers = {};
            if (!trial) cue("bird/breath", .4f);
            else if (!cityTrial) cue(trial == 1 ? "trial/Titan/stagger" : "trial/BigMother/stagger", .52f);
            // The short knockback ends at the hover anchor, even by the rim.
            hoverHeight = std::max(HoverClearance, bird.y);
            face = unit(flat(sonic - bird), unit(flat(look)));
            axis = approach(bird, face, 12, 58);
            parry = 0;
            break;
        case Phase::Rush:
            passHits = 0;
            axis = unit(flat(sonic - bird), axis);
            side = cross(Y, axis);
            origin = bird;
            view.manual = false;
            view.velocity = {};
            cue(TitanMix::triangleTake(round), .7f);
            cue("triangle_fx", .44f);
            break;
        case Phase::Down:
            comboDamage += std::min(TrianglePower, remainingUnits());
            if (remainingUnits() == 0) finishTime = tick;
            landed(SuperImpact::Weight::Finish, 1, "super/slam", .74f);
            if(!wizard())cue("shockwave", .52f);
            if (!trial) cue(finalRound() ? "bird/dead2" : "bird/damage2", .67f);
            if(!wizard())fx(Effect::Wave,trial==2 ? bird : trial ? flat(bird) : flat(bird)+Y*ground(bird));
            break;
        case Phase::Fall:
            cue("hurt2");
            axis = unit(flat(heading), -Z);
            side = cross(Y, axis);
            target = trial ? knock*NightRim : flat(limit(heroStart + flat(knock) * 3.8f, 58.f));
            target.y = ground(target);
            parry = parryAnim = parried = 0;
            boosted = false;
            feathers = {};
            break;
        default:
            break;
        }
    }
    void damage(int amount, Vec from)
    {
        if (amount <= 0 || !health || invulnerable || phase == Phase::Fall)
            return;
        health = std::max(0, health - amount);
        invulnerable = HurtTicks + 32;
        hurt = HurtTicks;
        loseCharge();
        gold = 0;
        queuedCross = false;
        parry = parryAnim = 0;
        if (boosted)
            boostEnd = tick;
        boosted = false;
        cue("rings", .38f);
        knock = unit(sonic - from) * .95f;
        if (trial)
        {
            guards = 0;
            hitOrigin = sonic;
            // Move radially out from the actual impact, including off-axis
            // hits. Never knock Sonic across the boss to reach the far wall.
            knock = guardian() ? unit(flat(sonic-from),unit(flat(sonic-bird),look))
                               : unit(flat(sonic),unit(flat(look),Z));
        }
        fx(Effect::Hurt, sonic);
        if (!health)
            enter(Phase::Fall);
        else
            cue((voice++ % 2) ? "hurt1" : "hurt2", .62f);
    }
    float wingFlex(float span, float sign) const
    {
        float phase = featherPhase * 2 - 3.1f * span + sign * .32f;
        return (.082f + .09f * span) * (std::sin(phase) + .31f * std::sin(phase * 2 + span));
    }
    // FxD1 moves with Thumb2. Apply the same roll and pitch as the posed
    // wing to the two outer release points before advancing any projectiles.
    Vec launchPoint(int pair, int wing) const
    {
        // Hip-relative FxB1 through FxD1, measured at fly_l_A keys
        // 6, 9, 12, 15 and 18. Interleave the spans between sockets.
        // Simulation owns the launches even when rendering skips a frame.
        static constexpr Vec sockets[] = {{3.70f, 2.08f, 2.09f},
                                          {5.52f, 2.03f, 2.38f},
                                          {7.33f, .55f, 3.09f},
                                          {8.15f, -2.54f, 4.39f},
                                          {6.60f, -7.04f, 5.52f}};
        Vec p = sockets[pair];
        p.x *= wing;
        if (pair < 3)
            return p;
        Vec pivot = pair == 3 ? Vec{6.45f, -2.16f, 3.70f} : Vec{4.40f, -4.42f, 4.04f};
        pivot.x *= wing;
        float pitch = wingFlex(1, float(wing)) * ease(airspeed / .92f);
        float roll = pitch * wing * .68f;
        Vec v = p - pivot;
        float y = v.x * std::sin(roll) + v.y * std::cos(roll);
        return pivot + Vec{v.x * std::cos(roll) - v.y * std::sin(roll),
                           y * std::cos(pitch) - v.z * std::sin(pitch),
                           y * std::sin(pitch) + v.z * std::cos(pitch)};
    }
    void fire(int pair, int volley, bool first)
    {
        Vec right = unit(cross(Y, look));
        float c = std::cos(wingTilt()), s = std::sin(wingTilt());
        for (int wing : {-1, 1})
        {
            auto it = std::find_if(feathers.begin(), feathers.end(), [](auto &f) { return f.age < 0; });
            if (it == feathers.end())
                return;
            auto &shot = *it;
            shot = {};
            shot.wing = wing;
            shot.age = 0;
            Vec local = launchPoint(pair, wing);
            shot.p = bird + right * (c * local.x - s * local.y) + Y * (s * local.x + c * local.y) +
                     look * local.z;
            shot.path.fill(shot.p);

            // Vary lead, line of approach and steering separately. Adjacent
            // feathers cross, climb and cut underneath each other. A stable
            // sequence makes a retry reproducible without a render-time RNG.
            int id = (volley * 5 + pair) * 2 + (wing > 0);
            shot.seed = (id + 1) * 2.399963f + round * 1.31f;
            float curve = std::sin(shot.seed), pace = std::cos(shot.seed * 1.73f);
            float bias = std::sin(shot.seed * .73f);
            // Mix both original silhouettes on each stroke and alternate
            // which wing leads with the faster, wider flat vanes.
            bool flat = ((pair + volley + (wing > 0)) & 1) != 0;
            shot.kind = flat ? Feather::Kind::Flat : Feather::Kind::Corkscrew;
            shot.lateral = wing * (12.f + 3.5f * pair + 5.f * bias) * (flat ? 1.28f : 1.f);
            shot.lift = 15.f * curve + 4.f * pace;
            shot.turn = (flat ? .056f : .078f) + .018f * curve + .004f * round;
            shot.speed = (flat ? 1.25f : 1.11f) + .12f * pace + .085f * round;
            shot.lead = flat ? .95f + .24f * bias : .67f + .46f * bias;
            shot.fuse = (flat ? 130 : 148) - 7 * round + int(10 * pace);
            Vec to = unit(sonic - shot.p);
            shot.across = unit(cross(Y, to), right);
            Vec cast =
                unit(to * .72f + shot.across * (shot.lateral * .035f) + Y * (shot.lift * .046f + .18f));
            shot.velocity = cast * (.64f * shot.speed);
            shot.right = unit(cross(Y, cast), right);
        }
        if (first)
            cue("bird/homing", .44f);
    }
    void projectiles(Vec old, const ArenaCollision *arena)
    {
        playerVelocity = lerp(playerVelocity, sonic - old, .25f);
        for (auto &shot : feathers)
        {
            if (shot.age < 0)
                continue;
            Vec before = shot.p;
            Vec previous = shot.tip();
            Vec to = sonic - before;
            float distance = len(to);
            // Commit the final stretch. A late direction or altitude change
            // beats a lead shot. A miss keeps moving until its own fuse expires.
            if (!shot.coasting &&
                ((shot.age > 15 && distance < (shot.flatVane() ? 17.f : 12.f) + 3.f * shot.lead &&
                  dot(to, shot.velocity) > 0) ||
                 shot.age >= shot.fuse - 10))
                shot.coasting = true;
            Vec aim = unit(shot.velocity);
            if (!shot.coasting)
            {
                float leadTime = std::min(40.f, distance / shot.speed) * shot.lead;
                Vec intercept = limit(sonic + playerVelocity * leadTime);
                float u = ease((distance - 14.f) / 38) * (1 - ease((shot.age - 21.f) / 50));
                float sweep = std::sin(shot.seed + shot.age * .092f);
                Vec offset = shot.across * (shot.lateral + 8 * sweep) +
                             Y * (shot.lift + 7 * std::cos(shot.seed + shot.age * .068f));
                Vec target = intercept + offset * u;
                target.y = std::max(4.5f, target.y);
                aim = unit(target - before, aim);
            }
            shot.steer(aim);
            shot.p += shot.velocity;
            ++shot.age;
            shot.path[shot.age % shot.path.size()] = shot.position();
            Vec tip = shot.tip();
            float surface = arena ? arena->contact(previous, tip, breakTick < 0) : 2.f;
            if (!arena && tip.y <= ground(tip))
                surface = 1;
            Vec at = lerp(previous, tip, surface);
            bool hit =
                swept(previous - old, at - lerp(old, sonic, surface), shot.flatVane() ? 1.13f : 1.38f);
            if (hit || surface <= 1 || shot.age >= shot.fuse)
            {
                fx(Effect::Detonate, at);
                if (tick - lastExplosion >= 5)
                {
                    cue("bird/explode", .30f);
                    lastExplosion = tick;
                }
                shot.age = -1;
                if (hit || len(at - sonic) < 4.8f)
                    damage(8, at);
                if (phase == Phase::Fall)
                    return;
            }
        }
    }
    void move(Pad p, const ArenaCollision *arena = nullptr)
    {
        TitanFlight::stick(p.x, p.y);
        Vec f = view.manual ? view.forward() : unit(flat(bird - sonic), unit(flat(heading), -Z));
        Vec right = view.manual ? view.right() : cross(f, Y);
        if ((p.held & Boost) && std::hypot(p.x, p.y) < .15f && !parry && !hurt)
            p.y = 1;
        if (hurt)
        {
            view.velocity = {};
            if(cityTrial){cityHurt(arena);return;}
            if (trial)
            {
                float u = sat(float(HurtTicks-hurt)/RimFlight);
                float radius = std::lerp(len(flat(hitOrigin)),NightRim,1-(1-u)*(1-u));
                sonic = limit(knock*radius + Y*(hitOrigin.y + 2.2f*std::sin(Pi*u)),NightRim);
            }
            else
            {
                sonic = limit(sonic + knock);
                knock = knock * .87f;
            }
            heading = unit(bird - sonic, heading);
            return;
        }
        Vec input = f * p.y + right * p.x;
        if (len(input) > 1)
            input = unit(input);
        bool dash = (p.held & Boost) && len(input) > .1f && !parry;
        if (dash && !boosted)
        {
            boostStart = tick;
        }
        if (!dash && boosted)
            boostEnd = tick;
        boosted = dash;
        float level = vulnerable() ? bird.y : std::clamp(bird.y, 9.f, 19.f);
        if (view.manual)
        {
            // Same acceleration and boost ramp as the shield fight, at
            // the speed of this arena. Only movement or boost translates Sonic.
            float blend = boostWeight;
            TitanFlight::boost(dash,blend);
            float speed = .43f + .70f*blend;
            view.velocity += (input * speed - view.velocity) * TitanFlight::Acceleration;
            Vec next = flightBounds(sonic + view.velocity);
            view.velocity = next - sonic;
            sonic = next;
        }
        else
            sonic = flightBounds(sonic + input * (dash ? 1.13f : .43f) + Y * ((level - sonic.y) * .032f));
        const float rim = trial ? trialRadius() : 8.5f;
        if (vulnerable() && distance() < rim)
            sonic = bird + unit(sonic - bird, axis) * rim;
        heading = unit(meleeTarget() - sonic, heading);
        travel = input;
        if (!dash && !vulnerable() && beginGuard(p.tap,parry,recover,parryAnim))
        {
            parrySide = (dives % 2) ? -1 : 1;
            cue("swipe", .26f);
        }
    }
    void bufferAttacks(const Pad &p)
    {
        record(p.tap, p.held);
        for (unsigned next : p.followUps)
            if (next) record(next, p.held);
    }
    void combo(Pad p)
    {
        if (hurt || parry || !canFight(phase))
        {
            clearCombo(false);
            return;
        }
        bufferAttacks(p);
        const bool flame = !trial && flaming();
        const bool inReach = close() && !(cityTrial && city.move==Move::Guarded);
        const Action action = advanceCombat(tick,inReach && !flame,parryAnim);
        if (action == Finish)
        {
            stormContact(true);
            if(health)enter(Phase::Rush);
            return;
        }
        if (action != None)
        {
            cue(action == Kick ? ((voice++ % 2) ? "kick1" : "kick2") :
                action == Left ? "punch1" : "punch2", .45f);
            cue("swipe", .33f);
        }
        int beat = contactIndex();
        if (beat < 0 || !inReach) return;
        if (flame)
        {
            // Whiffs are harmless. A connecting strike meets the fire
            // shield and uses the same hit and immunity as body contact.
            damage(BodyDamage,bird);
            clearCombo(false);
            return;
        }
        if(cityTrial && trial==2)cityPressure();
        if(cityTrial && trial==2 && city.move==Move::Guarded)return;
        bool gained=connect(beat);
        const int power = vulnerable() ? (beat<2 ? JabPower : KickPower) : (beat<2 ? 1 : 2);
        normalHit(power);
        hitFlash = 9;
        staggerTick = tick;
        staggerPower = beat<2 ? .39f : .63f;
        landed(beat < 2 ? SuperImpact::Weight::Jab : SuperImpact::Weight::Kick,
               (beat & 1) ? 1 : -1, beat < 2 ? "super/jab" : "super/kick", .52f);
        if (gained) cue(charged() ? "bird/damage2" : "bird/damage1", .53f);
        stormContact(true);
    }
    Vec point(int i) const
    {
        float high = i % 2 ? 1.f : -1.f;
        float lane = std::sin(i * 2.0943951f + .6f);
        return origin + (side * lane + axis * std::sqrt(1.f - lane * lane)) * (-high * 13.f) +
               Y * (high * 6.6f);
    }
    bool finisher() const
    {
        return phase == Phase::Rush || phase == Phase::Down || phase == Phase::Results;
    }
    int slamAge() const
    {
        return phase == Phase::Rush ? frame - Slam : phase == Phase::Results ? Knockout : frame;
    }
    // landing_storm ends exactly where storm begins. Use the original
    // grounded wind-up and all four turns before the next flying stroke.
    int stormTime() const
    {
        return round == 0 && !timedRecovery ? 0 : (finalRound() ? 72 : 80);
    }
    int launchTime() const
    {
        return frame - std::max(0, stormTime() - 12);
    }
    float recovery(int age) const
    {
        return finalRound() ? 0.f : ease((age - RiseStart + 6.f) / 16);
    }
    // Compress the chest for a few frames. Release with a short, damped rebound
    // as the wings hit. The hip and chest scale share the same ground anchor.
    static float chest(int age)
    {
        float squash = ease((age + 3.f) / 4) * (1 - ease((age - 4.f) / 9));
        float settle = ease((age - 12.f) / 6) * (1 - ease((age - 18.f) / 10));
        return 1 - .29f * squash - .065f * settle;
    }
    Vec slamBird(int age) const
    {
        const float drop = sat(1 + age / float(Slam - Strike));
        float bounce = ease((age - 5.f) / 6) * (1 - ease((age - 11.f) / 7));
        float y = ground(origin) + 1.26f * chest(age) + .27f * bounce;
        if (!finalRound())
        {
            // Lift the chest first, then let the tail uncoil through the
            // vertical part of landing_storm without dragging on the floor.
            y += 3.1f * ease((age - RiseStart + 5.f) / 14) +
                 (14.64f - ground(origin)) * ease((age - RiseStart - 8.f) / 30);
        }
        return lerp(origin, flat(origin) + Y * y, drop * (.72f + .28f * drop));
    }
    Vec slamHero(int age) const
    {
        float drive = ease(1 + age / float(Slam - Strike));
        Vec onBack = slamBird(age) + axis * 1.58f + Y * (1.25f + (1.45f - .4f * drive) * chest(age));
        if (finalRound())
        {
            // Rise off the shoulder, arc around the fallen bird and coast
            // through the white fade. The arc starts at the planted glove.
            Vec exit = approach(origin, axis * 4.5f + side * 7.6f, 8.83f, 61.f);
            float t = std::max(0.f, age - 11.f) / 18.f;
            float glide = 1 - (1 + t) * std::exp(-t);
            float yaw = std::atan2(dot(exit, side), dot(exit, axis)) * glide;
            Vec out = axis * std::cos(yaw) + side * std::sin(yaw);
            float radius = 1.58f + (8.83f - 1.58f) * glide;

            // Let the first lift overshoot, sink, then catch the next
            // hover beat. Start it at the crest so the velocities match.
            float lift = ease((age - 6.f) / 28.f);
            float air = std::max(0.f, age - 34.f);
            float height = 8.f + (.4f + .42f * (1 - ease(air / 40))) * std::cos(air * .092f);
            return flat(origin) + out * radius +
                   Y * (onBack.y + (height - onBack.y) * lift + .4f * std::sin(Pi * lift));
        }
        float lift = ease((age - 6.f) / 26);
        float away = ease((age - 15.f) / 65.f);
        Vec exit = approach(origin, axis, 27.2f, 59.f) * 23.f;
        return lerp(flat(onBack), flat(origin) + exit, away) +
               Y * (onBack.y + (12.f - onBack.y) * lift + 2.7f * std::sin(Pi * lift));
    }
    Vec rushPos(int t) const
    {
        if (t < PassStart)
            return lerp(heroStart, point(0), ease(t / float(PassStart)));
        if (t < Climb)
        {
            int a = (t - PassStart) / PassTicks;
            float q = float((t - PassStart) % PassTicks) / PassTicks;
            Vec delta = point(a + 1) - point(a);
            // Each diagonal cuts the center, with a short banking turn at either end.
            Vec pivot = (point(a + 1) + point(a)) * .5f;
            return pivot - delta * (.5f * std::cos(Pi * q)) + (origin - pivot) * std::sin(Pi * q);
        }
        if (t < Apex)
            return lerp(point(Passes), origin + Y * 26.f, ease(float(t - Climb) / (Apex - Climb))) +
                   side * (6 * std::sin((t - Climb) * Pi / (Apex - Climb)));
        if (t < Strike)
        {
            float q = float(t - Apex) / (Strike - Apex);
            return lerp(origin + Y * 26.f, slamHero(Strike - Slam), q * q);
        }
        return slamHero(t - Slam);
    }
    void rush()
    {
        sonic = rushPos(frame);
        heading = unit(rushPos(frame + 1) - rushPos(frame - 1), -Y);
        if (frame >= PassStart && frame < Climb)
        {
            int local = (frame - PassStart) % PassTicks;
            if (!local)
                cue("bird/whoosh", .35f);
            if (local == PassTicks / 2)
            {
                ++passHits;
                fx(Effect::Hit, origin);
                hitFlash = 5;
                staggerTick = tick;
                staggerPower = .43f;
                landed(SuperImpact::Weight::Pass, passHits & 1 ? -1 : 1, "super/kick", .47f);
            }
        }
        if (frame == Apex - 9)
            cue("triangle_fx", .49f);
        if (frame >= Apex)
            look = unit(lerp(look, axis, ease(float(frame - Apex) / (Strike - Apex))));
        if (frame == Strike)
            landed(SuperImpact::Weight::Heavy, 1, "super/heavy", .58f);
        if (frame >= Strike)
            bird = slamBird(frame - Slam);
        if (frame == Slam)
        {
            enter(Phase::Down);
            hitFlash = 4;
        }
    }
    void down()
    {
        bird = slamBird(frame);
        sonic = slamHero(frame);
        heading = unit(lerp(-Y, unit(bird - sonic), ease((frame - 6.f) / 21)));
        if (frame == 2)
            contactStop = 2;
        if (!finalRound() && frame == RiseStart + 8)
            cue("bird/storm1", .51f);
        if (!finalRound() && frame >= Recover)
        {
            settleDamage();
            heading = -axis;
            enter(Phase::Ignite);
        }
        else if (finishTime && frame >= Knockout)
            enter(Phase::Results);
    }
    // Prefer a nearby patch of level paving when the knockback would
    // put Sonic astride the step around the recessed mosaic.
    void findLanding(const ArenaCollision &arena)
    {
        auto height = [&](Vec p) {
            float t = arena.contact(flat(p) + Y * 2.f, flat(p) - Y * 2.f);
            return t <= 1 ? 2.f - 4.f * t : ground(p);
        };
        Vec center = flat(target);
        Vec radialDir = unit(center);
        float best = 1.e6f;
        for (float offset : {0.f, -1.5f, 1.5f, -3.f, 3.f, -4.5f, 4.5f, -6.f, 6.f})
        {
            Vec p = center + radialDir * offset;
            if (len(p) > 59.f)
                continue;
            float low = height(p), high = std::max(low, arena.surfaceTop(p, 1.12f));
            for (int i = 0; i < 12; i++)
            {
                float y = height(p + radial(i * Pi / 6) * 1.22f);
                high = std::max(high, y);
                low = std::min(low, y);
            }
            float cost = high - low + .0015f * std::abs(offset);
            if (cost < best)
            {
                best = cost;
                target = p + Y * high;
            }
            if (best < .009f)
                break;
        }
    }
    float retryFade() const
    {
        return phase == Phase::Fall ? ease((frame - RetryFade) / 29.f) : 0.f;
    }
    void fall(const ArenaCollision *arena)
    {
        if (frame == 1 && arena)
            findLanding(*arena);
        float age = float(frame - Land);
        float u = sat(frame / float(Land));
        // Accelerate to impact, carry a little sideways momentum into
        // the landing, and dissipate the rebound before the retry fade.
        float slide = sat(frame / float(Land + 9));
        sonic = lerp(flat(heroStart), flat(target), 1 - (1 - slide) * (1 - slide));
        float bounce = ease((age - 2) / 4) * (1 - ease((age - 6) / 6));
        sonic.y = target.y + .23f + (heroStart.y - target.y - .23f) * (1 - u * u) + .13f * bounce;
        if (waterLanding && frame>=Land)
        {
            int t = frame-Land;
            // Keep the follow camera at the splash after submerging.
            sonic.y = Sea+.18f - std::min(3.6f,.44f*t + .009f*t*t);
            if (!t) cue("trial/splash",.72f);
        }
        else if (frame == Land)
        {
            fx(Effect::Landing, flat(sonic) + Y * target.y);
            cue("impactL", .40f);
            contactStop = 2;
        }
        if (frame >= RetryTime)
        {
            unsigned stage = route();
            auto nextTiming = timing;
            *this = Fight{};
            timing = nextTiming;
            startTrial(stage);
        }
    }
    Vec travel{};
    void updateAnimation()
    {
        float planar = std::hypot(heading.x, heading.z);
        TitanFlight::turn(tick, std::atan2(-heading.x, -heading.z), std::atan2(heading.y, planar), planar,
                          flightYaw, flightPitch);
        Vec right{std::cos(flightYaw), 0, -std::sin(flightYaw)};
        Vec front = cross(Y, right);
        Vec forward = front * std::cos(flightPitch) + Y * std::sin(flightPitch);
        TitanFlight::weights(dot(travel, right), dot(travel, cross(right, forward)), dot(travel, forward),
                             bank, ascend, speed);
        TitanFlight::boost(boosted, boostWeight);
    }
    // Sweep both moving actors. The breast, head and inner wing flames
    // hurt on contact. The dive and its fly-through own a separate parry hit.
    void orbitContact(Vec oldPlayer, Vec oldBird, Vec oldLook)
    {
        Vec a = oldPlayer - oldBird, b = sonic - bird;
        auto touch = [&](Vec from, Vec to, float radius) { return swept(a - from, b - to, radius); };
        if (touch({}, {}, 5.5f) || touch(oldLook * 4.8f, look * 4.8f, 2.85f))
            damage(BodyDamage, bird);
        else
            for (float sign : {-1.f, 1.f})
            {
                auto wing = [&](Vec forward) { return cross(Y, forward) * (4.2f * sign) + Y + forward; };
                if (touch(wing(oldLook), wing(look), 2.7f))
                {
                    damage(BodyDamage, bird + wing(look));
                    break;
                }
            }
    }
    // One complete counter and Triangle sequence per round of each night trial.
    // Flight, combo, charged aura, damage and Results share the regular clock.
    // The routing mask has one bit per World Map entry. Inside a family
    // the original two attack sets retain their local indices.
    bool cityTrial = false;
    unsigned trial = 0;
    unsigned trialSlot() const { return cityTrial ? trial + 1 : trial - 1; }
    unsigned route() const { return trial ? 1u << trialSlot() : 0; }
    int introDuration() const {return cityTrial ? EnterTime : trial ? TrialIntro : IntroTime;}
    int strikes = 0;
    static constexpr float TrialScale = 2.f;
    static constexpr int DropTime = 42, TrialRoar = DropTime + 54;
    static constexpr int TrialIntro = TrialRoar + NameTime;
    float dropHeight() const
    {
        float u = sat(float(frame)/DropTime);
        return (trial == 1 ? 56.f : 50.f) * (1-u*u);
    }
    float trialRadius() const { return cityTrial ? cityRadius() : trial == 1 ? 14.5f : 16.f; }
    enum class NightMove { Wave, Spin, Triple, BodySlam, Stretch, Sweep };
    static constexpr std::array<int,3> ClubHits{124,177,225};
    static constexpr int WaveHit = 100, SpinHit = 69, BodyHit = 108, StretchHit = 75, SweepHit = 99;
    static constexpr int WaveTicks = 16, SlamDamage = 60, RimFlight = 20;
    static constexpr float NightRim = 47.f, DomeRange = 36.5f, DomeAspect = 1.54f;
    Vec swingAim{}, slamOrigin{}, hitOrigin{};
    // World-space origin of the current stance. The moving Reference joint
    // is extracted once on the simulation clock and removed from skinning.
    Vec court{};
    float stepTravel = 0, stepLimit = 8.5f;
    Vec nextStance() const
    {
        if (trial != 1) return court;
        // The two heels land 11.3 units behind the start of the throw.
        // Fold the legs under the pelvis and plant around that point.
        return flat(limit(court-axis*8.95f, 8.5f));
    }
    int waveAt = -1000, breakAt = -1;
    static constexpr float Sea = -1.75f;
    bool waterLanding = false;
    // Keep the attack variant independent of the air-front treatment.
    int waveStyle() const { return trial == 1 ? 1 : 2; }
    int pressureStyle() const { return 1; }
    static constexpr int NightParries = 4;
    NightMove chosen = NightMove::Triple;
    int staggerContact = 0;
    bool waveHit = false;
    NightMove nightMove() const
    {
        if (trial == 2)
        {
            const int i = strikes % 5;
            return i == 0 ? NightMove::BodySlam : i == 4 ? NightMove::Sweep : NightMove::Stretch;
        }
        return strikes ? chosen : NightMove::Wave;
    }
    bool leftPunch() const { return nightMove() == NightMove::Stretch && ((strikes%5 + round)%2 == 0); }
    // Offsets are cumulative through a three-hit string. Each new
    // interval is picked independently, never by scaling the entire clip.
    std::array<int,3> offsets{};
    std::array<int,6> lastWindup{-1000,-1000,-1000,-1000,-1000,-1000};
    void scheduleNight()
    {
        stepTravel = 0;
        stepLimit = std::max(8.5f,len(flat(court)));
        // Choose once when starting an attack. The renderer and pause
        // menu can query the committed move without consuming randomness.
        if (trial == 1 && strikes)
        {
            // Either choice can repeat. Favour a change of weapon after
            // the first fair draw so whole rounds of sweeps are rare.
            bool sweep = strikes == 1 ? timing.pick(0,1) != 0 :
                (chosen == NightMove::Spin) == (timing.pick(0,3) == 0);
            chosen = sweep ? NightMove::Spin : NightMove::Triple;
        }
        const NightMove move = nightMove();
        offsets = {};
        if (move == NightMove::Wave || move == NightMove::BodySlam) guards = 0;
        if (move == NightMove::Wave || move == NightMove::BodySlam) return;
        int &prior = lastWindup[int(move)];
        offsets[0] = prior = timing.pick(-11,17,prior);
        if (move == NightMove::Triple)
        {
            int lead = timing.pick(-8,15);
            int firstGap = ClubHits[1]-ClubHits[0];
            int secondGap = ClubHits[2]-ClubHits[1];
            offsets[1] = offsets[0]+lead;
            offsets[2] = offsets[1]+timing.pick(-8,15,firstGap+lead-secondGap);
        }
    }
    int clubHit(int i) const { return ClubHits[i]+offsets[i]; }
    int trialContact() const
    {
        if (vulnerable()) return staggerContact;
        switch (nightMove())
        {
        case NightMove::Wave: return WaveHit;
        case NightMove::Spin: return SpinHit+offsets[0];
        case NightMove::Triple: return clubHit(std::min(dives,2));
        case NightMove::BodySlam: return BodyHit;
        case NightMove::Stretch: return StretchHit+offsets[0];
        default: return SweepHit+offsets[0];
        }
    }
    int moveLength() const
    {
        switch (nightMove())
        {
        case NightMove::Wave: return 166;
        case NightMove::Spin: return 163+offsets[0];
        case NightMove::Triple: return 298+offsets[2];
        case NightMove::BodySlam: return 165;
        case NightMove::Stretch: return 128+offsets[0];
        default: return 204+offsets[0];
        }
    }
    // Convert elapsed time to the original 60 Hz motion. Ease the extra
    // frames into the windup only. Keep the last 14 ticks through contact
    // and the following recoil at native speed for a readable release.
    float motionFrame(float t) const
    {
        const bool triple = nightMove()==NightMove::Triple;
        float source=t;
        for (int i=0; i<(triple ? 3 : 1); ++i)
        {
            const int dt = offsets[i]-(i ? offsets[i-1] : 0);
            if (!dt) continue;
            float start = i ? clubHit(i-1)+5.f : 3.f;
            float end = (triple ? clubHit(i) : trialContact())-14.f;
            source -= dt*ease((t-start)/(end-start));
        }
        return source;
    }
    // All motion times are 60 Hz, including the original club socket keys.
    float attackTime(float t) const
    {
        t = motionFrame(t);
        switch (nightMove())
        {
        case NightMove::Wave: return (t-12)*118.f/(WaveHit-12);
        // The left fist passes the forward axis at source key 34.5.
        case NightMove::Spin: return t-23.f*ease((t-SpinHit-7.f)/87.f);
        case NightMove::Triple: return (t-12)*1.25f;
        case NightMove::BodySlam: return t<=BodyHit ? (t-10)*120.f/(BodyHit-10) :
                                        120.f+(t-BodyHit)*(28.f/57);
        // Use the open palm at source key 51. Its height is driven by
        // the locked flight path, so the wrist never parks on the floor.
        case NightMove::Stretch: return t<=StretchHit ? (t-5)*(102.f/(StretchHit-5)) :
                                                    102.f + (t-StretchHit)*1.86f;
        // The extended arm crosses the guard at source frame 52.8.
        // Keep the contact pose on the same tick as the parry and sound.
        default: return (t-SweepHit+88.f)*1.2f;
        }
    }
    // Reference.z in game units, sampled at the original 30 Hz. These
    // channels are constant outside the weight transfers below.
    float stepDistance() const
    {
        const float key = .5f*attackTime(float(frame));
        auto sample = [key](float start, const auto &values) {
            float x = std::clamp(key-start,0.f,float(values.size()-1));
            int i = std::min(int(x),int(values.size())-2);
            return std::lerp(values[i],values[i+1],x-i);
        };
        if (nightMove()==NightMove::Wave)
            return sample(51, std::array{0.f,.365f,1.285f,2.519f,3.794f,4.835f,5.369f,5.477f});
        if (nightMove()!=NightMove::Triple) return 0;
        if (key<100) return sample(67,std::array{0.f,.124f,.430f,.789f,1.020f,1.082f});
        if (key<131) return sample(100,std::array{1.082f,1.182f,1.463f,1.864f,2.256f,2.509f,2.587f});
        return sample(131,std::array{2.587f,2.687f,2.978f,3.402f,3.820f,4.096f,4.185f});
    }
    float waveRadius() const
    {
        const float u = sat(float(tick-waveAt)/WaveTicks);
        return std::lerp(2.f,DomeRange,u*(1.27f-.27f*u));
    }
    // A tall, rounded cap. Use the same cross section for damage and the
    // rendered surface. An outward boost to the rim clears it at any height.
    static float domeWidth(float heightFraction)
    {
        float h2 = heightFraction*heightFraction;
        return std::sqrt(std::max(0.f,1-h2*h2));
    }
    bool insideDome(Vec at) const
    {
        const float radius = waveRadius();
        const float h = (at.y-slamOrigin.y)/(radius*DomeAspect);
        return h<=1 && len(flat(at-slamOrigin))<=radius*domeWidth(h);
    }
    void nextNightMove()
    {
        ++strikes;
        // The mallet string has three separate contacts. Carry the
        // streak through the recoil and into the next random choice.
        frame = dives = 0;
        if (phase == Phase::Orbit) scheduleNight();
    }
    // Swing and contact use one mark, tracked through the impact tick.
    // Park it during follow-through so the fist never drags behind Sonic.
    Vec strikePoint() const { return swingAim; }
    bool strikeConnects() const
    {
        // Only the leading face of the swing is live. Sample the same
        // short arc as the rendered contact, never a disc around the boss.
        auto move = nightMove();
        Vec d = sonic-strikePoint();
        Vec normal = move == NightMove::Stretch ? Y :
                     move == NightMove::Triple ? unit(Y-look) : cross(Y,look);
        float along = dot(d,normal);
        float width = trial == 1 ? 3.45f : 3.15f;
        float depth = move == NightMove::Stretch ? 1.85f : 2.1f;
        Vec across = d-normal*along;
        return dot(across,across)/(width*width) + along*along/(depth*depth) <= 1;
    }
    void attackTrial()
    {
        const NightMove move = nightMove();
        const bool titan = trial == 1;
        const int hit = trialContact();
        const int dt = frame-hit;
        const bool triple = move == NightMove::Triple;
        const bool ground = move == NightMove::Wave || move == NightMove::BodySlam;
        const int lock = ground ? 38 : 0;
        const int previous = triple && dives ? clubHit(dives-1) : -30;
        if (frame <= hit-lock && frame > previous+10)
        {
            Vec aim = unit(flat(sonic-court),look);
            float angle = std::atan2(dot(aim,cross(Y,look)),dot(aim,look));
            float step = std::clamp(angle*.23f,-.17f,.17f);
            look = unit(look*std::cos(step) + cross(Y,look)*std::sin(step),Z);
        }
        if (!ground && dt <= 0 && (frame > previous+10 || !dt)) swingAim = sonic;
        if (titan)
        {
            // Leave an escape lane beyond the opening dome.
            // Accumulate the authored step along its current heading.
            // Turning between two planted strides must not add travel.
            float travel = stepDistance();
            court = flat(limit(court + look*(travel-stepTravel),move == NightMove::Wave ? stepLimit : 16.f));
            stepTravel = travel;
            bird = trialTarget();
        }
        if (move == NightMove::Wave)
        {
            if (frame == 34) cue("trial/Titan/charge",.54f);
            if (dt == -15) cue("trial/Titan/swing",.56f);
            if (dt == 12) cue("trial/Titan/travel",.34f);
        }
        const auto crosses = [&](float key) {
            return motionFrame(float(frame-1)) < key && motionFrame(float(frame)) >= key;
        };
        if (move == NightMove::Spin && crosses(26)) cue("trial/Titan/spin",.57f);
        if (triple && dives < 3)
        {
            if (crosses(float(ClubHits[dives] - (dives == 0 ? 10 : dives == 1 ? 16 : 24))))
                cue(dives == 0 ? "trial/Titan/wind1" : dives == 1 ? "trial/Titan/wind2" : "trial/Titan/wind3",.58f);
        }
        if (!titan && frame == 9) cue("trial/BigMother/windup",.42f);
        if (move == NightMove::Stretch && dt == -10) cue("trial/BigMother/punch",.6f);
        if (move == NightMove::Sweep && dt == -23) cue("trial/BigMother/sweep",.61f);
        if (ground && dt == 0)
        {
            waveAt = tick;
            if (breakAt < 0) breakAt = tick;
            // The slam drives a pressure dome out from the boss. Keep
            // the local stone burst where the tip of the club lands.
            slamOrigin = flat(bird);
            waveHit = false;
            fx(Effect::Landing, titan ? slamOrigin+look*36.f : slamOrigin);
            cue(titan ? "trial/Titan/slam" : "trial/BigMother/land",.72f);
            cue(titan ? "trial/Titan/wave" : "shockwave",.52f);
        }
        if (!titan && breakAt>=0 && tick-breakAt==14)
            cue("trial/crack",.46f);
        // Guard and boost never grant immunity on the advancing front.
        if (tick-waveAt <= WaveTicks && !waveHit && insideDome(sonic))
        {
            waveHit = true;
            damage(SlamDamage,slamOrigin);
            if (phase == Phase::Fall) return;
        }
        if (!ground && dt == 0 && (!triple || dives < 3))
        {
            const bool connected = strikeConnects();
            if (triple)
            {
                ++dives;
                cue(dives==3 ? "trial/Titan/hit3" : "trial/Titan/hit",.52f);
            }
            if (connected && parry)
            {
                cue("parry", .74f);
                fx(Effect::Parry, sonic);
                parry = 0;
                parried = 24;
                contactStop = 3;
                if (++guards == NightParries)
                {
                    staggerContact = hit;
                    enter(Phase::Collapse);
                }
            }
            else
            {
                // An unguarded swing breaks the streak, including
                // when damage immunity from a prior hit is still active.
                guards = 0;
                if (connected) damage(25, bird);
            }
        }
        if (phase == Phase::Orbit && frame >= moveLength()) nextNightMove();
    }
    Vec trialTarget() const { return court + Y * (trial == 1 ? 8.6f : 7.4f) * TrialScale; }
    void startTrial(unsigned stage)
    {
        cityTrial = stage == 4 || stage == 8;
        trial = cityTrial ? stage / 4 : stage;
        if (!stage) return;
        if (cityTrial) { cityStart(); return; }
        bird = trialTarget();
        sonic = Vec{31,13,32};
        heading = unit(bird - sonic);
    }
    // The source clips share a 30 Hz time line. Keep the boost contacts on
    // integer simulation ticks and reserve the remaining health for impact.
    static constexpr int GroundSlam = 78, TitanEnd = 108;
    static constexpr int BellyEntry = 17, Dash = 4, InsideTicks = 88, Breakout = BellyEntry + InsideTicks;
    static constexpr int Crest = 32, Touchdown = 68;
    static constexpr float ArcHeight = 106.f;
    // Height of the hips in the braced pose. The rendered shoes, knee and
    // glove use the local surface below them for the last part of contact.
    static constexpr float BraceHeight = .383f;
    // The first raised ice shelf starts at radius 15.68. Leave room
    // for the landing camera on any bearing, including its recoil.
    static constexpr float InnerLanding = 11.75f, OuterLanding = 21.f;
    float braceRadius = OuterLanding;
    float braceSurface = 0;
    void chooseBrace(const ArenaCollision *objects)
    {
        // Sweep a box covering the boots, hand and shoulders along the
        // line from the impact to the near plane, including camera shake.
        // Do this once per flight. The spline uses the same spot on replay.
        braceRadius = OuterLanding;
        braceSurface = 0;
        if (!objects) return;
        for (;;)
        {
            Vec foot = axis * braceRadius;
            float support = objects->surfaceTop(foot, 1.15f, 12.f);
            bool blocked = support > .05f;
            for (int j = 1; !blocked && j <= 5; ++j)
            {
                Vec q = foot + (axis*3.6f-side*2.45f)*(j*.2f);
                blocked = objects->surfaceTop(q, .92f, 12.f) > .05f;
            }
            if (!blocked || braceRadius == InnerLanding)
            {
                braceSurface = std::max(0.f,support);
                return;
            }
            braceRadius = std::max(InnerLanding,braceRadius-.5f);
        }
    }
    static constexpr int MotherHold = Touchdown + 39;
    static constexpr std::array<int, 3> TitanBlows{15, 33, 66};
    // Retime the original spline and camera together. Sample the exact
    // contact keys, including the odd-numbered chest and ground frames.
    static constexpr int SlamKey = 183;
    static float titanTime(float t)
    {
        if (t <= TitanBlows[0]) return t*(36.f/TitanBlows[0]);
        if (t <= TitanBlows[1]) return 36 + (t-TitanBlows[0])*(42.f/(TitanBlows[1]-TitanBlows[0]));
        if (t <= TitanBlows[2]) return 78 + (t-TitanBlows[1])*(77.f/(TitanBlows[2]-TitanBlows[1]));
        return 155 + (t-TitanBlows[2])*((SlamKey-155.f)/(GroundSlam-TitanBlows[2]));
    }
    static constexpr std::array<int, Passes> MotherBlows{
        BellyEntry+9, BellyEntry+25, BellyEntry+41, BellyEntry+58, BellyEntry+70, BellyEntry+81};
    int impactTime() const { return trial == 1 ? GroundSlam : Breakout; }
    int finishAge() const { return phase == Phase::Rush ? frame - impactTime() : frame; }
    bool inside() const { return !cityTrial && trial == 2 && phase == Phase::Rush && frame >= BellyEntry; }
    float flareUp() const
    {
        if (trial != 2 || !finisher() || phase == Phase::Results)
            return 0;
        float rise = ease((finishAge() + float(InsideTicks)) / InsideTicks);
        float pulse = 1 - ease(float(tick - staggerTick) / 7);
        return (.15f * rise + .85f * rise * rise * rise + .18f * pulse) * (1 - ease(finishAge() / 19.f));
    }
    float nightKey() const
    {
        if (phase == Phase::Results) return 300;
        if (phase == Phase::Down)
            return trial == 1 ? 146 + frame * .56f : 212 + frame * .67f;
        if (trial == 1)
        {
            float t = titanTime(float(frame));
            if (t <= 36) return 84 + t*.5f;
            if (t <= 78) return 102 + (t-36)/3.f;
            return 116 + 30.f*(t-78)/(SlamKey-78);
        }
        // Trim the windup only. Keep the body reactions, rising gold
        // light and the six internal punches locked to the source clip.
        return frame < BellyEntry ? 48.f*frame/BellyEntry : 48.f + 164.f*(frame-BellyEntry)/InsideTicks;
    }
    // Sweep the ankles, send the exposed back upward, then drive the chest
    // down. The animation is posed about Hips so its limbs can follow through
    // independently of the Super Sonic launch through all three contacts.
    Vec nightPos(float across, float height, float ahead) const
    {
        return axis * ahead + side * across + Y * height;
    }
    // Actor-local distances scale with the boss. The hero, boots, floor
    // clearance and the landing camera stay in world units.
    Vec trialPos(float x, float y, float z) const
    {
        return court + nightPos(x,y,z)*TrialScale;
    }
    Vec titanCenter(float t) const
    {
        if (t < 78)
        {
            float q = sat((t - 36)/42);
            return trialPos(0, 4 + 6.7f*q*(2-q), -3.5f - 1.3f*q);
        }
        if (t < 155)
        {
            float q = (t - 78)/77;
            return trialPos(0, 10.7f + 12.3f*q + 26.f*q*(1-q), -4.8f - 3.7f*ease(q));
        }
        float u = sat((t-155)/(SlamKey-155.f));
        // Carry the lateral momentum of the overhead hook into the drive.
        // Both the glove path and the hip pivot use this same curve.
        float drift = std::sin(Pi*u);
        return trialPos(-.88f*drift, 23 - 20.39f*u*(.25f+.75f*u), -8.5f-.56f*drift);
    }
    float titanTilt(float t) const
    {
        float pull = ease((t-36)/37);
        float rock = std::sin((t-78)*.078f)*ease((t-78)/12)*(1-ease((t-136)/22));
        return -.1f - 1.47f*pull + .19f*rock;
    }
    // Keep the leading knuckles over the upper chest while the back
    // rotates under it. The final surface adjustment follows the posed skin.
    Vec punchOffset() const { return nightPos(-.60f,4.14f,-4.925f); }
    Vec throwPos(int at) const
    {
        const float t = titanTime(float(at));
        struct Mark { int tick; Vec point; };
        const Mark marks[] = {
            {0, heroStart}, {14,trialPos(8.6f,5.2f,7.4f)}, {24,trialPos(10.4f,2.9f,.6f)},
            {36,trialPos(2.72f,2.1f,-1.80f)}, {47,trialPos(-8.8f,2.05f,-2.2f)},
            {54,trialPos(-10.3f,1.9f,-5.6f)}, {63,trialPos(-4.8f,1.72f,-7.4f)},
            {70,trialPos(-1.1f,3,-7.12f)}, {78,trialPos(0,8.18f,-6.5f)},
            {88,trialPos(4.8f,12.8f,-6.9f)}, {101,trialPos(12,18,-8.1f)},
            {115,trialPos(14.4f,28,-9)}, {128,trialPos(9.7f,35.1f,-10.05f)},
            {138,trialPos(2.8f,35.8f,-10.7f)}, {146,trialPos(-.15f,31.7f,-10.95f)},
            {155,titanCenter(155)+punchOffset()}, {SlamKey,titanCenter(SlamKey)+punchOffset()}};
        if (t >= 155)
            return titanCenter(t) + punchOffset();
        int i = 0;
        while (t > marks[i+1].tick) ++i;
        auto tangent = [&](int n) {
            if (!n) return (marks[1].point-heroStart)*(.7f/marks[1].tick);
            if (marks[n].tick==155) return -Y*(40.78f*.31f/(SlamKey-155));
            return (marks[n+1].point - marks[n-1].point)*(1.f/(marks[n+1].tick-marks[n-1].tick));
        };
        float span = float(marks[i+1].tick-marks[i].tick);
        float u = sat((t-marks[i].tick)/span);
        return lerp(marks[i].point,marks[i+1].point,ease(u)) +
               (tangent(i)*(1-u)-tangent(i+1)*u)*(span*u*(1-u));
    }
    Vec breakPos(int t) const
    {
        constexpr int kick = BellyEntry-Dash;
        Vec start = trialPos(-1,5.6f,15.5f);
        Vec hit = trialPos(0,4,4);
        if (t < kick)
        {
            float u = sat(t/float(kick));
            return lerp(heroStart,start,ease(u)) + side*(1.7f*std::sin(Pi*u));
        }
        if (t < BellyEntry)
        {
            float u = (t-kick)/float(Dash);
            return lerp(start,hit,u*(.66f+.34f*u));
        }
        return lerp(hit,trialPos(0,5,0),ease((t-BellyEntry)/2.f));
    }
    Vec nightExit(int age) const
    {
        if (trial == 1)
        {
            float lift = ease((age - 6.f) / 36);
            Vec contact = titanCenter(SlamKey) + punchOffset();
            Vec away = trialPos(4.4f*std::sin(lift*2),5.31f+3.65f*lift+.43f*std::sin(age*.091f),
                                -10.2f+8.f*lift) + Y*.52f;
            // Compress for two ticks, then carry the rebound into flight.
            float spring = age <= 2 ? -.23f*ease(age/2.f) :
                           age < 10 ? -.23f + 2.04f*(1-(10-age)*(10-age)/64.f) :
                           1.81f*(1-ease((age-10.f)/12));
            return lerp(contact,away,ease((age-6.f)/16)) + Y*spring
                   + axis*(.43f*ease((age-2.f)/10)*(1-ease((age-12.f)/10)));
        }
        // One flight from breakout to the brace. Move forward across the
        // crest while vertical speed changes sign. The two parabolas meet
        // with identical position and velocity even at the inner landing.
        if (age <= Touchdown)
        {
            float u = sat(age/float(Touchdown));
            float k = (age-Crest)/float(age < Crest ? Crest : Touchdown-Crest);
            float from = age < Crest ? 10.f : BraceHeight+braceSurface;
            float y = std::lerp(ArcHeight,from,k*k);
            float v = .5f+.5f*std::tanh((age-Crest)*.12f);
            const float end = .5f+.5f*std::tanh(-Crest*.12f);
            const float span = .5f+.5f*std::tanh((Touchdown-Crest)*.12f)-end;
            return nightPos(0,y,braceRadius*(.10f*u+.90f*(v-end)/span));
        }
        float lift = ease((age - Touchdown - 29.f) / 56);
        return nightPos(0, std::lerp(BraceHeight+braceSurface, 10.6f + .38f * std::sin(age*.079f), lift), braceRadius + lift * 2.f);
    }
    Vec returnDirection(int age) const
    {
        // Rotate feet down about the lateral axis only after the bank.
        Vec d = unit(nightExit(age+1)-nightExit(age-1),-Y);
        float flip = ease((age-Touchdown+15.f)/11);
        if (flip == 0) return d;
        if (flip == 1) return Y;
        const float angle = std::acos(std::clamp(d.y,-1.f,1.f))*(1-flip);
        Vec ahead = unit(lerp(unit(flat(d),axis),axis,flip),axis);
        return Y*std::cos(angle) + ahead*std::sin(angle);
    }
    void nightRush()
    {
        bool titan = trial == 1;
        const int *hits = titan ? TitanBlows.data() : MotherBlows.data();
        look = unit(lerp(look, axis, ease(frame / 18.f)));
        sonic = titan ? throwPos(frame) : breakPos(frame);
        heading = titan ? unit(throwPos(frame+2) - throwPos(frame-2), -axis) : unit(trialPos(0,4,2)-sonic, -axis);
        if (titan)
        {
            look = unit(lerp(look,axis,ease(frame/12.f)),axis);
            constexpr int dive = TitanBlows[2]-6;
            if (frame > dive) heading = unit(lerp(heading, -Y - axis*.04f, ease((frame-dive)/4.f)));
            if (frame == 5)
            {
                boostStart = tick;
                cue("boost", .37f);
            }
            if (frame == GroundSlam) boostEnd = tick;
        }
        else if (frame == BellyEntry-Dash)
        {
            boostStart = tick;
            cue("boost", .45f);
        }
        else if (frame == BellyEntry)
        {
            boostEnd = tick;
            landed(SuperImpact::Weight::Pass, -1, "super/kick", .47f);
            fx(Effect::Hit, sonic);
        }
        if (passHits < (titan ? int(TitanBlows.size()) : Passes) && frame == hits[passHits])
        {
            ++passHits;
            if (titan && passHits == 3) contactStop = 1;
            staggerTick = tick;
            hitFlash = 4;
            if (titan)
                fx(Effect::Hit, sonic + heading * (passHits == 3 ? 1.55f : .91f));
            const bool heavy = titan ? passHits == 3 : passHits == Passes;
            landed(heavy ? SuperImpact::Weight::Heavy : SuperImpact::Weight::Pass,
                   passHits & 1 ? 1 : -1, (heavy || !(passHits & 1)) ? "super/heavy" : "super/kick",
                   .39f + passHits * .032f);
        }
        if (frame == impactTime() - (titan ? 13 : 25)) cue("triangle_fx", .55f);
        if (frame >= impactTime())
        {
            bird = titan ? trialPos(0, 2.8f, -10.2f) : trialPos(0, 4.8f, -.9f);
            sonic = nightExit(0);
            enter(Phase::Down);
            hitFlash = 5;
            if (!titan)
            {
                heading = unit(Y + axis * .05f);
                fx(Effect::Hit, bird);
            }
        }
    }
    // Play the knockdown in every round. Keep the same clock and
    // health bar when recovering, reserving the white fade for the KO.
    int riseLength() const { return trial == 1 ? 112 : 78; }
    int trialRiseStart() const { return trial == 1 ? 35 : Touchdown + 47; }
    float trialRise() const
    {
        return !finalRound() && phase == Phase::Down ?
                   sat(float(frame-trialRiseStart())/riseLength()) : 0.f;
    }
    void nightDown(const ArenaCollision *objects)
    {
        if (trial == 2 && frame == 1) chooseBrace(objects);
        sonic = nightExit(frame);
        if (!finalRound() && frame >= trialRiseStart())
        {
            float u = trialRise();
            float reset = ease(u);
            Vec stance = nextStance();
            sonic = lerp(sonic, limit(stance+nightPos(0,15,30),NightRim), reset);
            bird = lerp(trial == 1 ? trialPos(0,2.8f,-10.2f) : trialPos(0,4.8f,-.9f),
                        stance + Y*trialTarget().y, ease((u-.04f)/.82f));
            Vec aim = unit(bird-sonic,-axis);
            if (trial == 1)
                heading = aim;
            else
            {
                // Bank around after the landing instead of snapping through 180 degrees.
                float yaw = Pi*ease(u*1.65f);
                heading = unit(axis*std::cos(yaw) + side*std::sin(yaw) + Y*(aim.y*ease(u*1.65f)));
            }
            if (frame == trialRiseStart()+12) cue("swipe", .4f);
            if (u >= 1)
            {
                settleDamage();
                court = stance;
                strikes = guards = dives = 0;
                charges = passHits = 0;
                staggerPower = 0;
                look = axis;
                view = {};
                playerVelocity = {};
                enter(Phase::Orbit);
            }
            return;
        }
        if (trial == 1)
        {
            heading = unit(lerp(-Y - axis * .04f, unit(bird - sonic), ease((frame-7.f)/26.f)));
            if (frame == 2) contactStop = 1;
            if (finalRound() && frame >= TitanEnd) enter(Phase::Results);
            return;
        }
        heading = frame<Touchdown-4 ? returnDirection(frame) :
                  unit(lerp(Y,axis,ease((frame-Touchdown+4.f)/4.f)),axis);
        if (frame == Touchdown)
        {
            fx(Effect::Landing, flat(sonic));
            cue("slam", .74f);
            cue("shockwave", .55f);
            contactStop = 3;
        }
        if (finalRound() && frame >= Knockout + MotherHold) enter(Phase::Results);
    }
    // Empire and Shamar share FlightView, Combat, damage and the 60 Hz session clock.
    enum class Move { Enter, Power, Heal, Fire, Thunder, Merge, Staff, Hammer, Leap, Fist, Storm, Charge, Guarded, Dizzy, Finish, Land };
    struct City {
        struct Bolt { Vec p{},prev{},velocity{},bend{}; int life=0; };
        struct Mark { Vec p{}; float radius=0; int at=-200; };
        struct Burst { Vec p{}; float power=0; int at=-200; };
        std::array<Bolt,9> balls{};
        std::array<Mark,32> marks{};
        std::array<Burst,6> dust{};
        Move move=Move::Enter, resume=Move::Hammer;
        int t=0, wait=0, wait2=0, prior=-1, form=2, cast=0, cycle=0, volley=0, burst=0;
        int lastAggro=-100, pressure=0, shieldReady=0, stormCount=0;
        int stepTicks=0,staggerAt=-1,order=0, healCount=0, buffCount=0, release=-200;
        bool fireFirst=false, empowered=false, connected=false;
        bool approach=false;
        float stride=0, walkWeight=0;
        Vec plant{},forward=Z, launch{},origin{},collision{},strike{},returnPoint{};
        float angle=Pi;
        int restored=0;
    } city;
    static constexpr float MageSize=10.35f, GuardianSize=7.65f;
    bool wizard() const {return cityTrial && trial==1;}
    float cityRadius() const {return wizard()?10.0f:9.3f;}
    float cityHeight() const {return wizard()?11.8f:10.1f;}
    bool copies() const {return city.move==Move::Fire || city.move==Move::Thunder || city.move==Move::Merge;}
    bool heavy() const {return city.move==Move::Hammer || city.move==Move::Leap || city.move==Move::Fist;}
    static constexpr int ChargeWindup=47, RunIn=14;
    // The leading armor is 8.8 units forward on the strike key.
    // The contact sweep already accounts for the player radius.
    static constexpr float ShoulderReach=8.8f;
    static constexpr float FireRadius=3.35f;
    static constexpr int CastTime=360, MergeTime=70, EnterTime=278;
    float spread() const {
        if(city.move==Move::Merge)return 1-ease(city.t/float(MergeTime));
        return copies()? (city.cast==0?ease(city.t/63.f):1.f):0;
    }
    Vec copyPoint(int i) const {
        float s=spread();
        Vec p=radial(city.angle+2*Pi*i/3.f);
        return p*(36.8f*s) + Y*((cityHeight()+s*std::sin(city.angle*2+i)*2.35f));
    }
    // Shamar's central ptrboss_ground_hh_stone00 paving ends at
    // x = -41.99/+42.05 and z = +/-50.28 after the stage transform.
    static constexpr float CourtX=42.f, CourtZ=50.28f, PlayerInset=.85f;
    static constexpr float GuardianStride=14.54f, WalkSpeed=GuardianStride/26.f;
    bool guardian() const { return cityTrial && trial==2; }
    static constexpr float ShockRange=14.f;
    bool electrified() const {
        return guardian() && phase==Phase::Orbit && city.move==Move::Storm;
    }
    void stormContact(bool connected){
        // Share the ordinary hurt cooldown with bolts and contact. This
        // also covers a hit that connects on the same tick as a touch.
        if(electrified() && (connected || len(sonic-bird)<=ShockRange))
            damage(BodyDamage,bird);
    }
    static constexpr int StormTicks=195;
    // A vertical capsule protects the feet, chest and head through a
    // follow-through. Leave the air above the head open to flight.
    static constexpr float BodyGap=9.35f;
    float guardianClearance() const {
        float above=std::max(0.f,sonic.y-bird.y-7.5f);
        // The swept shoulder has its own narrow contact lane. The
        // planted arm and folded hammer need room during recovery.
        float gap=city.move==Move::Charge?BodyGap:13.25f;
        return std::sqrt(std::max(0.f,gap*gap-above*above));
    }
    void separateGuardian(Vec old){
        const float radius=guardianClearance();
        const Vec offset=flat(sonic-bird);
        if(dot(offset,offset)>=radius*radius)return;
        const Vec axis=unit(offset,unit(flat(old-bird),look));
        const Vec center=flat(bird)+Y*sonic.y;
        Vec target=center+axis*radius;
        // Clamping the projected point back to a wall leaves it inside
        // the armor. Find the nearest feasible circle/edge intersection.
        constexpr float x=CourtX-PlayerInset,z=CourtZ-PlayerInset;
        if(std::abs(target.x)>x || std::abs(target.z)>z){
            float best=-1.e9f;
            auto consider=[&](Vec d){
                Vec p=center+d;
                if(std::abs(p.x)>x+.0001f || std::abs(p.z)>z+.0001f)return;
                float score=dot(d,axis);
                if(score>best){best=score;target=p;}
            };
            for(float sign:{-1.f,1.f}){
                float dx=sign*x-center.x,dz=sign*z-center.z;
                if(std::abs(dx)<radius){
                    float span=std::sqrt(radius*radius-dx*dx);
                    consider({dx,0,span});consider({dx,0,-span});
                }
                if(std::abs(dz)<radius){
                    float span=std::sqrt(radius*radius-dz*dz);
                    consider({span,0,dz});consider({-span,0,dz});
                }
            }
        }
        sonic=courtPoint(target,PlayerInset);
    }
    static Vec courtPoint(Vec p,float margin){
        return {std::clamp(p.x,margin-CourtX,CourtX-margin),p.y,
                std::clamp(p.z,margin-CourtZ,CourtZ-margin)};
    }
    // The feet need clearance for a planted turn. Leave enough room
    // to reach a player at the diagonal limit of the court.
    static constexpr float FootInset=6.4f;
    static Vec guardianPlant(Vec p){return flat(courtPoint(p,FootInset));}
    Vec flightBounds(Vec p) const {
        // Applying the shared 60-unit disk first clips all four corners.
        return cityTrial ? bounds(p,wizard()) : limit(p);
    }
    static Vec bounds(Vec p,bool mage) {
        p.y=std::clamp(p.y,4.5f,32.f);
        if (!mage) return courtPoint(p,PlayerInset);
        // Empire City paving in Duel.bin reaches +/-57.6 by +/-58.1.
        // The four 15-unit corner cuts have diagonal outward normals.
        constexpr float xEdge=57.6f-PlayerInset, zEdge=58.1f-PlayerInset;
        constexpr float diagonal=100.7f-1.41421356f*PlayerInset;
        float x=std::abs(p.x), z=std::abs(p.z);
        float trim=std::max(0.f,(x+z-diagonal)*.5f);
        float px=std::clamp(x-trim,0.f,xEdge), pz=std::clamp(z-trim,0.f,zEdge);
        if (trim>0) {
            px=std::clamp(px,diagonal-zEdge,xEdge);
            pz=diagonal-px;
        }
        return {std::copysign(px,p.x),p.y,std::copysign(pz,p.z)};
    }
    void cityBegin(Move next){
        auto &q=city;
        q.move=next;q.t=0;q.origin=flat(bird);q.wait=q.wait2=0;
        q.launch=sonic;q.forward=unit(flat(sonic-bird),look);
        q.stepTicks=0;q.stride=q.walkWeight=0;q.connected=q.approach=false;
        q.staggerAt=-1;
        if(guardian()){
            q.forward=unit(flat(look),Z);
            q.plant=q.origin;
            q.approach=(heavy()||next==Move::Charge) && !guardianReady();
        }
        if(heavy()||next==Move::Charge||next==Move::Staff) {
            q.prior=q.wait=timing.pick(1,25,q.prior);
            q.wait2=timing.pick(0,19);
        }
        if(next==Move::Fire||next==Move::Thunder) {
            q.form=next==Move::Fire?0:1;
            q.volley=0;
        }
        if(next==Move::Power || next==Move::Heal){
            q.cast=0;q.form=next==Move::Power?2:4;q.empowered=false;
            q.fireFirst=timing.pick(0,1)==0;q.angle=Pi;
        }
        if(next==Move::Storm){
            ++q.stormCount;q.marks={};q.launch=q.origin;
        }
        if(next==Move::Staff)guards=0;
        if(next==Move::Dizzy){
            q.balls={};q.marks={};
            enter(Phase::Collapse);
        }
    }
    // After touchdown ptra_start takes one step into the hammer swing.
    // Retain the planted endpoint for the rest of the introduction and
    // the first attack. The model track's reverse drift is removed at load.
    static constexpr float EntryAdvance=8.0556f;
    static float guardianEntryZ(float t){
        return 4.7f*ease((t-68.f)/24.f)+(EntryAdvance-4.7f)*ease((t-104.f)/8.f);
    }
    Vec citySpawn() const {return Z*(wizard()?24.f:29.f+EntryAdvance)+Y*10.f;}
    static float guardianSidestep(float t){
        // The head hits at 112 and crosses the original hover again on the lift.
        // Clear both arcs, then settle before the approach to the play camera.
        return ease((t-79.f)/26.f)*(1-ease((t-183.f)/53.f));
    }
    void cityStart(){
        bird=Y*cityHeight();sonic=citySpawn();
        heading=unit(bird-sonic);look=Z;
    }
    void cityCycle(){
        guards=0;city.pressure=0;city.balls={};city.marks={};
        ++city.cycle;
        enter(Phase::Orbit);
        if(wizard())cityBegin(bossHealth()<50.f ? Move::Heal : Move::Power);
        else {city.order=0;cityBegin(Move::Hammer);}
    }
    void raiseDust(Vec p,float w) {
        auto &q=city;
        q.dust[q.burst++%q.dust.size()]={flat(p),w,tick};
    }
    int cityContact()const{
        switch(city.move){
        case Move::Staff:return city.wait+149;
        case Move::Hammer:return city.stepTicks+city.wait+104;
        case Move::Leap:return city.stepTicks+city.wait+117;
        case Move::Fist:return city.stepTicks+city.wait+80;
        case Move::Charge:return city.stepTicks+city.wait+ChargeWindup+RunIn;
        default:return -1000;
        }
    }
    // Special plays through key 85 on the randomized first beat. Start
    // the native spin cue as the wrist turns, before full speed at key 48.
    int whirlStart()const{return (cityContact()*43+42)/85;}
    int secondContact()const{return cityContact()+103+city.wait2;}
    void cityPressure() {
        auto &q=city;
        if(!heavy()||q.t>cityContact()-11||tick<q.shieldReady)return;
        if(tick-q.lastAggro>91)q.pressure=0;
        q.lastAggro=tick;
        if(++q.pressure<2 || timing.pick(0,99)>=std::min(85,25+q.pressure*10))return;
        q.resume=q.move;q.pressure=0;q.shieldReady=tick+260;
        cityBegin(Move::Guarded);cue("trial/g48",.65f);
    }
    void cityStrike(bool second=false) {
        auto &q=city;
        if(parry && !hurt) {
            parry=0;parried=24;contactStop=3;
            ++guards;cue("parry",.77f);fx(Effect::Parry,sonic);
            if((second && guards==2) || (!wizard()&&guards>=3))q.staggerAt=q.t+7;
            return;
        }
        guards=0;
        if(invulnerable||!health)return;
        damage(q.move==Move::Charge?24:(q.empowered?22:17),bird);
    }
    void cityHurt(const ArenaCollision *arena=nullptr){
        float u=sat(float(HurtTicks-hurt)/RimFlight);
        Vec out=wizard()?knock*76.f:courtPoint(flat(hitOrigin)+knock*27.f,PlayerInset);
        Vec next=bounds(lerp(flat(hitOrigin),out,u*(2-u))+Y*(hitOrigin.y+2.2f*std::sin(Pi*u)),wizard());
        // Ordinary hurt takes a shorter flight within the court. Sweep each
        // step, including high-speed movement across a thin railing.
        if(arena && len(next-sonic)>.0001f){
            constexpr Vec pad{1.52f,1.52f,1.52f};
            float h=arena->boxEntry(sonic,next,Z,-pad,pad);
            if(h<=1)next=lerp(sonic,next,std::max(0.f,h-.015f/std::max(.015f,len(next-sonic))));
        }
        sonic=next;
        heading=unit(bird-sonic);
    }
    void cityWave(int n,float radius,int warning,bool broad) {
        auto &q=city;
        q.release=tick+warning;
        for(int i=0;i<n;i++){
            Vec at;
            for(int k=0;k<16;k++){
                if(wizard() && !i) at=flat(sonic);
                else if(wizard())at=radial(timing.pick(0,628)*.01f)*std::sqrt(float(timing.pick(9,1980)));
                else {
                    int x=int(CourtX-radius),z=int(CourtZ-radius);
                    at={float(timing.pick(-x,x)),0,float(timing.pick(-z,z))};
                }
                bool open=true;
                for(auto &other:q.marks)
                    if(other.at>tick-16 && len(at-other.p)<radius*1.77f)open=false;
                if(open||i==0)break;
            }
            for(auto &m:q.marks)if(m.at<tick-18){m={at,radius,q.release};break;}
        }
        cue(broad?"trial/g14":"trial/m08",broad?.48f:.28f);
    }
    void citySalvo(){
        auto &q=city;
        int n=q.volley++;
        for(int i=0;i<3;i++){
            Vec source=copyPoint(i),dir=unit(flat(sonic-source));
            Vec sideDir=cross(Y,dir);
            for(int lane=-1;lane<=1;lane++){
                auto b=std::find_if(q.balls.begin(),q.balls.end(),[](auto &h){return !h.life;});
                if(b==q.balls.end())return;
                // Each caster sends a plunging shot, a rising skimmer and a wide hook.
                int laneKind=(i+lane+1+round+n)%3;
                float sign=((i+round+(lane==0))&1)?1.f:-1.f;
                float pitch=laneKind==0?1.85f:laneKind==1?-1.52f:.31f;
                float bank=laneKind==2?1.84f:.59f;
                b->p=b->prev=source+dir*6.2f+Y*(3.f+pitch)+sideDir*(4.65f*lane);
                b->bend=sideDir*(bank*sign)+Y*pitch;
                b->velocity=unit(dir+b->bend)*(.493f+.023f*lane+.018f*round);
                b->life=184;
            }
        }
        cue("trial/m13",.30f);q.release=tick;
    }
    void cityHazards(Vec old){
        auto &q=city;
        for(auto &h:q.balls)if(h.life){
            h.prev=h.p;
            int age=184-h.life;
            float speed=len(h.velocity);
            float lift=1-ease((age-8.f)/35.f);
            Vec aim=unit(sonic-h.p)+h.bend*lift;
            // Bank above the paving and dive back through the player's altitude.
            float floorTurn=sat((FireRadius+4.f-h.p.y)*.22f);
            aim.y=std::max(aim.y,-1.8f+floorTurn*3.5f);
            if(age<128)h.velocity=unit(lerp(unit(h.velocity),unit(aim),
                     .079f+.034f*sat(age/50.f)+floorTurn*.18f))*speed;
            h.p+=h.velocity;
            bool hit=swept(h.prev-old,h.p-sonic,FireRadius+.55f);
            if(!--h.life||hit||h.p.y<FireRadius||len(flat(h.p))>53){
                if(hit)damage(q.empowered?9:7,h.prev);
                h.life=0;
                if(hit||age<180)fx(Effect::Detonate,h.p);
                if(phase==Phase::Fall)return;
            }
        }
        if(q.release==tick && q.move!=Move::Fire)cue(wizard()?"trial/x53":"trial/g20",.64f);
        for(auto &m:q.marks)if(m.at==tick&&len(flat(sonic)-m.p)<m.radius){
            damage(wizard()?(q.empowered?17:14):24,m.p);
            break;
        }
    }

    void mageCycle(){
        auto &q=city;int t=q.t;
        if(q.move==Move::Power || q.move==Move::Heal){
            bool heal=q.move==Move::Heal;
            bird=lerp(q.origin,{},ease((t-13)/115.f))+Y*cityHeight();
            if(t==10)cue(heal?"trial/m18":"trial/m19",.68f);
            if(t==93){
                if (heal)
                {
                    // Healing adds actual HP. It must not scale later hits.
                    const int gain = std::min(6, 9 - q.restored);
                    q.restored += gain;
                    comboDamage = std::max(-round * Segment, comboDamage - gain * Rounds);
                    ++q.healCount;
                }
                else {q.empowered=true;++q.buffCount;}
            }
            if(t>=162)cityBegin(q.fireFirst?Move::Fire:Move::Thunder);
        }
        else if(copies()){
            bool merge=q.move==Move::Merge;
            q.angle+=.0062f*(merge?spread():1.f);
            bird=copyPoint(0);
            if(q.move==Move::Fire){
                if(t==38)cue("trial/m12",.62f);
                if(t==96)citySalvo();
            }
            if(q.move==Move::Thunder){
                if(t==52)cue("trial/m14",.6f);
                if(t>=55 && t<221 && (t-55)%32==0)cityWave(2+round,4.75f,40,false);
                if(t==269)cityWave(12+round*2,6.4f,59,true);
            }
            if(merge){
                if(t==38)cue("trial/m27",.63f);
                if(t>=MergeTime){bird=Y*cityHeight();q.balls={};q.marks={};cityBegin(Move::Staff);}
            }
            else if(t==(q.move==Move::Fire?260:CastTime)){
                if(q.cast++==0)cityBegin(q.fireFirst?Move::Thunder:Move::Fire);
                else cityBegin(Move::Merge);
            }
        }
        else if(q.move==Move::Staff){
            const int a=cityContact(),b=secondContact();
            int d=t-a;
            // Only the drop on key 85 and follow-up swipe on key 26 can hit.
            bool follow=t>a;
            int age=t-(follow?b:a);
            if(age<=0){
                float lead=ease((age+59)/59.f);
                Vec toward=unit(flat(sonic)-q.origin,look);
                Vec goal=flat(sonic)-toward*(follow?17.19f:18.75f);
                bird=flat(limit(lerp(q.origin,goal,lead),36.f))+Y*cityHeight();
                q.strike=sonic;
                if(age==0)q.origin=flat(bird);
            }
            // All three sounds follow the attack clock. Only the two contact
            // cues lead their peaks (10 and 7 ticks) ahead of the parries.
            if(t==whirlStart())cue("trial/m25",.37f);
            if(d==-10)cue("trial/m26",.53f);
            if(t==b-7)cue("trial/m06",.56f);
            if(t==a || t==b)cityStrike(t==b);
            if(t>b+69)cityCycle();
        }
    }
    // The export subtracts a linear translation to put each take back
    // at zero. These are the differences between its impact and end
    // keys in court units (including the leap's lateral displacement).
    // Transfer the travel to the fight while the recovery foot steps.
    struct FollowThrough {
        Vec step;
        float impact,plant;
        float fraction(float key) const {return ease((key-impact)/(plant-impact));}
        Vec world(Vec facing) const {return facing*step.z+cross(Y,facing)*step.x;}
    };
    static FollowThrough followThrough(Move move){
        switch(move){
        case Move::Hammer:return {{0,0,9.1372f},104,144};
        case Move::Leap:return {{-2.2985f,0,7.5890f},104,144};
        case Move::Fist:return {{0,0,12.3031f},80,104};
        // The spin starts 6.097 behind the opening stance and lands
        // 14.5962 ahead of that take's origin.
        case Move::Storm:return {{0,0,8.4992f},106,144};
        default:return {{},0,1};
        }
    }
    static constexpr float RecoveryRate=1.04f;
    void carryGuardian(float key){
        const auto motion=followThrough(city.move);
        if(key==motion.impact){
            city.origin=flat(bird);
            city.plant=guardianPlant(city.origin+motion.world(look));
        }
        // Resolve the landing once. The next move inherits this position
        // even on a miss, a parry or a change in Sonic's direction.
        bird=lerp(city.origin,city.plant,motion.fraction(key))+Y*cityHeight();
    }
    struct AttackRange {
        float engage,shortest,longest,radius;
    };
    AttackRange guardianRange() const {
        // Maximum engagement distance, weapon limits and combined
        // contact radius. There is no minimum-distance retreat.
        switch(city.move){
        case Move::Fist:   return {25.f,10.35f,45.f,3.35f};
        case Move::Leap:   return {48.f,12.f,35.f,5.6f};
        case Move::Charge: return {40.f,ShoulderReach,54.f,4.1f};
        default:           return {24.f,11.65f,33.5f,4.9f};
        }
    }
    Vec guardianAim(Vec old,float ticks,bool charge=false) const {
        // Predict from the motion already seen, never from the next input.
        // Normal flight circles the boss. A free camera travels in a line.
        Vec v=flat(sonic-old);
        float speed=len(v);
        if(speed<.001f || ticks<=0 || hurt)return sonic;
        float lead=charge?ticks:ticks*std::lerp(.48f,1.f,sat((speed-.43f)/.7f));
        v=v*std::min(1.f,1.13f/speed);
        Vec rel=flat(old-bird);
        if(view.manual || len(rel)<5.f)
            return bounds(sonic+v*lead,false);
        Vec axis=unit(rel),side=cross(Y,axis);
        float turn=std::atan2(dot(v,side),len(rel)+dot(v,axis));
        Vec now=unit(flat(sonic-bird),axis);
        float radius=std::max(cityRadius()-1.5f,len(flat(sonic-bird))+lead*dot(v,axis));
        Vec future=now*std::cos(turn*lead)+cross(Y,now)*std::sin(turn*lead);
        return bounds(flat(bird)+future*radius+Y*sonic.y,false);
    }
    void turnGuardian(Vec target,float maxTurn){
        Vec to=unit(flat(target-bird),look);
        float a=std::atan2(dot(cross(look,to),Y),dot(look,to));
        float yaw=std::clamp(a,-maxTurn,maxTurn);
        look=unit(look*std::cos(yaw)+cross(Y,look)*std::sin(yaw),Z);
        city.forward=look;
    }
    bool guardianReady() const {
        Vec delta=flat(sonic-bird);
        float range=len(delta);
        return range<=guardianRange().engage && dot(delta,look)>=.989f*range;
    }
    void stepGuardian(){
        auto &q=city;
        q.stepTicks=q.t;
        turnGuardian(sonic,.19f);
        Vec delta=flat(sonic-bird);
        float gap=len(delta)-guardianRange().engage;
        float alignment=sat((dot(look,unit(delta,look))-.68f)/.32f);
        float speed=WalkSpeed*ease(q.t/8.f)*alignment;
        // Pursuit only closes the gap. Never reverse to maintain spacing.
        // Stop at the first viable swing and hand the clock to the attack.
        float travel=std::clamp(gap+.02f,0.f,speed);
        Vec next=guardianPlant(bird+look*travel);
        Vec moved=next-flat(bird);
        q.stride+=len(moved);
        q.walkWeight=std::clamp(q.walkWeight+(len(moved)>.01f?.18f:-.14f),0.f,1.f);
        bird=next+Y*cityHeight();
        q.origin=q.plant=next;
        q.approach=!guardianReady();
    }
    Vec guardianImpactAt(Vec aim) const {
        const auto r=guardianRange();
        float reach=std::clamp(dot(flat(aim-bird),look),r.shortest,r.longest);
        return flat(bird)+look*reach+Y*std::clamp(aim.y,5.f,city.move==Move::Fist?14.f:15.f);
    }
    void guardianCycle(Vec old){
        auto &q=city;int t=q.t;
        const int contact=cityContact(),d=t-contact;
        if(q.move==Move::Guarded){
            turnGuardian(sonic,.16f);
            if(t>=59)cityBegin(q.resume);
            return;
        }
        if(q.move==Move::Storm){
            // Commit the spin on entry. Each warning stays at its original
            // random court position and only marked areas deal damage.
            if(t>=106 && t<=144)carryGuardian(float(t));
            if(t==18)cue("trial/g15",.62f);
            if(t==68)cityWave(23,6.8f,52,true);
            if(t>=StormTicks)cityBegin(Move::Charge);
            return;
        }
        const bool rush=q.move==Move::Charge,fist=q.move==Move::Fist,leap=q.move==Move::Leap;
        const int action=t-q.stepTicks;
        const int lock=fist?5:6;
        if(q.approach){
            // Resolve body overlap before the last facing check.
            separateGuardian(old);
            stepGuardian();return;
        }
        const auto zone=guardianRange();
        // The move owns the clock once it starts. Track aggressively,
        // then freeze the aim just before contact. Neither chasing nor
        // spacing corrections can replace an active attack or its recovery.
        if(d<=-(rush?RunIn:lock)){
            float lead=lock*ease((d+lock+12.f)/12.f);
            q.launch=guardianAim(old,lead);
            turnGuardian(q.launch,.225f);
        }
        if(rush){
            if(action==3)cue("trial/g24",.66f);
            if(d==-RunIn)cue("trial/g01",.74f);
            if(d>=-RunIn && d<=-lock && !q.connected){
                // Steer the run toward the intercept without restarting it.
                // Commit the last few ticks so a new dodge still matters.
                q.launch=flat(guardianAim(old,float(-d),true));
                Vec delta=q.launch-q.origin;
                float distance=std::clamp(len(delta)-zone.shortest,0.f,zone.longest);
                Vec dir=unit(delta,look);
                q.plant=guardianPlant(q.origin+dir*distance);
                // At a wall the direct endpoint may put one foot outside.
                // Slide the endpoint along that edge to the intersection
                // with the original reach circle, before launching.
                if(distance<zone.longest && len(q.launch-q.plant)>zone.shortest+.001f){
                    Vec nearPoint=guardianPlant(q.launch);
                    Vec along=q.plant-nearPoint;
                    Vec gap=q.launch-nearPoint;
                    Vec edge=unit(along,dir);
                    float projection=dot(gap,edge);
                    float room=projection+std::sqrt(std::max(0.f,
                        projection*projection+zone.shortest*zone.shortest-dot(gap,gap)));
                    q.plant=nearPoint+edge*std::clamp(room,0.f,len(along));
                }
            }
            if(d>=-RunIn && d<=0 && !q.connected){
                float u=sat((RunIn+d)/float(RunIn));
                Vec previous=flat(bird)+look*5.85f+Y*9.9f;
                // Advance only the remaining fraction of the path. Reapplying
                // a new endpoint to elapsed travel would pull the body sideways.
                auto path=[](float s){return s*s*(2.f-s);};
                float prev=path(std::max(0.f,u-1.f/RunIn));
                float weight=(path(u)-prev)/(1.f-prev);
                if(dot(q.plant-flat(bird),q.forward)>0.f)
                    bird=lerp(flat(bird),q.plant,weight)+Y*cityHeight();
                // Rotate the plate toward the locked point, never the live player.
                Vec face=unit(q.launch-q.plant,q.forward);
                look=unit(lerp(q.forward,face,ease(u)),face);
                // The front plate reaches 8.8 from the pivot. Sweep its
                // volume relative to Sonic, including a boost through the run.
                Vec plate=look*5.85f+Y*9.9f;
                q.strike=flat(bird)+plate;
                if((d==0 || (d>-RunIn && len(q.plant-q.origin)>1.f)) && swept(previous-old,q.strike-sonic,zone.radius)){
                    q.connected=true;
                    if(!parry||hurt)cue("trial/g21",.63f);
                    cityStrike();
                }
            }
        }else{
            if(action==5)cue(fist?"trial/g12":leap?"trial/g08":"trial/g06",.56f);
            if(d==-12)cue(fist?"trial/g13":leap?"trial/g18":"trial/g09",.64f);
            if(leap && d<=0){
                float key=104.f*action/(contact-q.stepTicks);
                if(key<=62.f){
                    // One forward jump. Choose its landing at takeoff.
                    // Tracking the target rotates the swing, never the path.
                    float advance=std::clamp(len(flat(sonic)-q.origin)-18.f,0.f,44.f);
                    q.plant=guardianPlant(q.origin+look*advance);
                }else{
                    bird=lerp(q.origin,q.plant,ease((key-62.f)/42.f))+Y*cityHeight();
                }
            }
            if(d<0)q.strike=guardianImpactAt(q.launch);
            else carryGuardian(followThrough(q.move).impact+RecoveryRate*d);
            if(!d){
                if(!fist)raiseDust(q.strike,leap?.78f:.53f);
                q.connected=swept(old-q.strike,sonic-q.strike,zone.radius);
                if(!q.connected||!parry||hurt)
                    cue(leap?"trial/g19":fist?"trial/g13":"trial/g10",.63f);
                if(q.connected)cityStrike();
            }
        }
        if(phase!=Phase::Orbit)return;
        if(!d && !q.connected)guards=0;
        if(d>=(rush?78:fist?54:74)){
            if(rush){q.order=0;cityBegin(Move::Hammer);}
            else if(q.move==Move::Hammer)cityBegin(Move::Leap);
            else if(leap)cityBegin(Move::Fist);
            else cityBegin(Move::Storm);
        }
    }
    // Distances are measured along the lens axis, offsets as a fraction
    // of that distance. The camera, pose, echo and sounds use one clock.
    struct RushMark { int tick; float across, high, distance, roll; };
    static constexpr RushMark GuardianRun[] = {
        { 0,  .00f,  .00f, 22.0f,  .00f},
        { 7,  .43f,  .17f, 17.7f,  .37f},
        {14, -.47f, -.12f, 13.6f, -.39f},
        {21,  .36f, -.17f, 10.4f,  .29f},
        {27, -.34f,  .16f,  7.6f, -.34f},
        {33,  .00f,  .00f,  5.1f,  .00f},
        {39,  .00f,  .00f,  1.9f,  .00f},
    };
    static constexpr int GuardianContact=GuardianRun[std::size(GuardianRun)-1].tick+1, GuardianFlurry=49;
    static constexpr int GuardianChanges=std::size(GuardianRun)-2;
    static RushMark guardianMark(float t) {
        // Two or three frames to cross the lens, then let the silhouette
        // register while Sonic keeps gaining depth. Never hold a still pose.
        t=std::clamp(t,0.f,float(GuardianContact-1));
        int k=1;
        while(t>GuardianRun[k].tick)++k;
        const auto &a=GuardianRun[k-1], &b=GuardianRun[k];
        const float u=(t-a.tick)/(b.tick-a.tick);
        const float change=ease((t-b.tick+2.7f)/2.7f);
        const float bank=ease((t-b.tick+4.f)/4.f);
        return {int(t),std::lerp(a.across,b.across,change),std::lerp(a.high,b.high,change),
                std::lerp(a.distance,b.distance,u),std::lerp(a.roll,b.roll,bank)};
    }
    Vec guardianCenter(float t) const {
        // Start exactly at the position of the last kick, including at
        // the arena rim, and strike at the original chest socket.
        const float u=sat(t/GuardianContact);
        return lerp(heroStart,flat(bird)+Y*7.92f+axis*2.1f,u*(.85f+.15f*u));
    }
    static constexpr int GuardianReveal=GuardianFlurry+10;
    static constexpr int GuardianRelease=126, GuardianReturn=194;
    // Both circles, their trails and the lance contacts use this clock.
    static constexpr int LowStart=6, LowEnd=20, LiftHit=30;
    static constexpr int HighStart=60, HighEnd=73, SlamHit=88;
    static constexpr int RoofHit=15, MageRecover=140;
    int lastImpact() const {return wizard()?SlamHit:GuardianContact+GuardianFlurry;}
    int guardianAge() const {return phase==Phase::Rush?frame-GuardianContact:phase==Phase::Down?frame+GuardianFlurry:GuardianReveal;}
    // A camera on the same side as the exit can put Sonic in front
    // of the Guardian in depth even after he's flown past its back.
    float guardianCameraSide(Vec exit) const {
        return dot(exit-bird,cross(Y,axis))>0.f ? -1.f : 1.f;
    }
    Vec guardianCamera(Vec exit,float drift) const {
        const float sign=guardianCameraSide(exit);
        return flat(bird)+axis*(10.6f+1.2f*drift)
               +cross(Y,axis)*(sign*(26.4f-1.4f*drift))+Y*(7.5f-1.1f*drift);
    }
    Vec guardianExit() const {
        const Vec center=flat(bird),side=cross(Y,axis);
        Vec best{};float score=-1.e6f;
        // Land almost on the rush axis. Try wider exits only when near a
        // wall. Favor the hammer side to keep the open hand clear.
        for(float offset:{.45f,-.45f,5.f,-5.f,9.f,-9.f,14.f,-14.f}){
            Vec test=bounds(center-axis*22.f+side*offset+Y*13.35f,false);
            const Vec d=flat(test-center);
            const Vec lens=guardianCamera(test,0);
            const float rear=-dot(d,axis),depth=dot(d,unit(center-lens));
            float value=std::min(20.f,rear)+.38f*std::min(18.f,len(d))
                    -.38f*std::abs(offset)-2.4f*std::max(0.f,13.f-len(d))
                    -1.5f*std::max(0.f,7.8f-depth)
                    -.9f*len(bounds(lens,false)-lens)+(guardianCameraSide(test)>0?4.f:0.f);
            if(value>score){score=value;best=test;}
        }
        return best;
    }
    int effectFrame()const{return city.t;}
    static constexpr int loopStart(bool high){return high?HighStart:LowStart;}
    static constexpr int loopEnd(bool high){return high?HighEnd:LowEnd;}
    static constexpr float LowAngle=.42f, HighAngle=2.24f;
    static constexpr float SeamSpeed=.14f;
    Vec orbitPoint(float angle,float radius,float height)const{
        return flat(bird)+(axis*std::cos(angle)+cross(Y,axis)*std::sin(angle))*radius+Y*height;
    }
    Vec ringAt(float time,bool high)const{
        float duration=float(loopEnd(high)-loopStart(high));
        float u=sat((time-loopStart(high))/duration);
        // Accelerate around the far side, arriving tangentially at the
        // same speed on both seams so the climb can continue the turn.
        float angle=2*Pi*u+(SeamSpeed*duration/(2*Pi)-1.f)*std::sin(2*Pi*u);
        float wave=1-std::cos(angle);
        return orbitPoint((high?HighAngle:LowAngle)+angle,(high?13.8f:14.6f)-.32f*wave,
                          (high?35.35f:9.25f)+(high?.79f:.53f)*wave);
    }
    static float liftAmount(float t){
        float u=sat((t-LiftHit)/float(HighStart-LiftHit));
        return 25.f*(1-(1-u)*(1-u)*(1-u))+2.8f*std::sin(Pi*u)*(1-u);
    }
    static float slamDrop(float t){
        float u=sat(t/RoofHit);
        return u*(.82f+.18f*u);
    }
    float spearLift() const {
        if(!wizard())return 0;
        if(phase==Phase::Rush)return liftAmount(float(effectFrame()));
        if(phase==Phase::Down)return 25.f*(1-slamDrop(float(frame)));
        return 0;
    }
    Vec loopFlight(float t) const {
        if(t<LowStart){
            float u=sat(t/LowStart);
            float r=std::lerp(len(flat(heroStart-bird)),14.6f,ease(u));
            return orbitPoint(LowAngle*u*u,r,std::lerp(heroStart.y,9.25f,ease(u)));
        }
        if(t<=LowEnd)return ringAt(t,false);
        if(t<HighStart){
            // One rising bank outside the sleeves. Match both orbit tangents
            // without stopping, backing up or dipping toward the chest.
            constexpr float dt=HighStart-LowEnd, sweep=HighAngle-LowAngle;
            float u=(t-LowEnd)/dt,v=1-u;
            auto seventh=[](float x){float q=x*x;return q*q*q*x;};
            float angle=LowAngle+sweep*u+(dt*SeamSpeed-sweep)*.2f*(1-2*u+seventh(u)-seventh(v));
            float radius=std::lerp(14.6f,13.8f,ease(u))+2.6f*16*u*u*v*v;
            return orbitPoint(angle,radius,9.25f+26.1f*ease((t-LiftHit+3)/(HighStart-LiftHit+3)));
        }
        if(t<=HighEnd)return ringAt(t,true);
        // Peel clear of the descending spear, turning back to see the impact.
        float u=sat((t-HighEnd)/(SlamHit-HighEnd));
        float angle=HighAngle+SeamSpeed*(SlamHit-HighEnd)*u*(1-u+u*u/3);
        return orbitPoint(angle,13.8f+3.5f*ease(u),35.35f+6.45f*ease(u));
    }
    Vec impactPath(float t) const {
        Vec ground=flat(bird), wing=cross(Y,axis);
        auto place=[&](float x,float h,float z){return ground+wing*x+Y*h+axis*z;};
        auto curve=[](Vec a,Vec c,Vec d,Vec b,float u){
            u=sat(u);
            return lerp(lerp(lerp(a,c,u),lerp(c,d,u),u),lerp(lerp(c,d,u),lerp(d,b,u),u),u);
        };
        if(wizard())return loopFlight(t);
        if(t<GuardianContact){
            const auto mark=guardianMark(t);
            return guardianCenter(t)+(wing*mark.across+Y*mark.high)*mark.distance;
        }
        Vec contact=place(0,7.92f,2.1f);
        return curve(contact,place(0,7.28f,-4.2f),lerp(ground+Y*9.5f,city.returnPoint,.76f),
                     city.returnPoint,sat((t-GuardianContact)/16.f));
    }
    void cityFinish(){
        auto &q=city;
        if(phase==Phase::Rush){
            if(!frame||q.move!=Move::Finish){
                cityBegin(Move::Finish);
                if(!wizard()){
                    q.returnPoint=guardianExit();
                    q.plant=look;
                }
                q.marks={};q.balls={};
            }
            int beat=effectFrame();
            sonic=impactPath(float(beat));
            Vec tangent=impactPath(float(beat+1))-impactPath(float(beat-1));
            if(wizard()){
                Vec toward=unit(flat(bird-sonic),-axis);
                float brake=ease((beat-HighEnd-3.f)/(SlamHit-HighEnd-3.f));
                heading=unit(lerp(unit(tangent,heading),toward,brake),toward);
            }
            if(!wizard()){
                float yaw=std::atan2(dot(cross(q.plant,axis),Y),dot(q.plant,axis));
                look=unit(q.plant*std::cos(yaw*ease(beat/float(GuardianContact-1)))+cross(Y,q.plant)*std::sin(yaw*ease(beat/float(GuardianContact-1))),axis);
                heading=-axis;
            }
            if(wizard()){
                if(beat==loopStart(false)||beat==loopStart(true))cue("swipe",.48f);
                if(beat==loopEnd(false)+1||beat==loopEnd(true)+1)cue("triangle_fx",.28f);
                if(beat==LiftHit)raiseDust(bird,.64f);
            }else{
                int elapsed=guardianAge();
                for(int i=1;i<=GuardianChanges;i++)
                    if(beat==GuardianRun[i].tick-2 && (i&1))cue("swipe",i==GuardianChanges?.48f:.28f);
                // The first blow already has a full contact below.
                if (elapsed > 0 && elapsed < GuardianFlurry-3 && elapsed % 6 == 0)
                    landed(SuperImpact::Weight::Flurry, elapsed % 12 ? -1 : 1, "super/kick", .29f);
            }
            const bool contact=wizard()?beat==LiftHit:(beat==GuardianContact||beat==GuardianContact+25);
            if(contact||beat==lastImpact()){
                // Each contact previews a fixed portion of the attack.
                passHits+=2;
                Vec hit=flat(bird)+Y*((wizard()?10.8f:7.92f)+spearLift());
                fx(Effect::Hit,hit);
                // Down scores the final contact once, including the slam.
                if (contact)
                    landed(SuperImpact::Weight::Heavy, passHits == 2 ? -1 : 1, "super/heavy", .49f);
            }
            if(beat>=lastImpact()){
                enter(Phase::Down);cityBegin(Move::Land);q.forward=axis;
                cue(wizard()?"trial/m24":"trial/g31",.67f);
            }
            return;
        }
        int t=frame;
        Vec recover=bounds(bird+q.forward*23+Y*3,wizard());
        if(wizard()){
            // Follow the blow down around the outside of the falling robe.
            float drop=.67f*slamDrop(t)+.33f*ease(t/(RoofHit+6.f)), arc=ease(t/92.f);
            float endAngle=HighAngle+SeamSpeed*(SlamHit-HighEnd)/3;
            float side=std::atan2(dot(flat(recover-bird),cross(Y,axis)),dot(flat(recover-bird),axis));
            float angle=std::lerp(endAngle,side,arc);
            float r=std::lerp(len(flat(heroStart-bird)),len(flat(recover-bird)),arc);
            sonic=orbitPoint(angle,r,std::lerp(heroStart.y,recover.y,drop));
            if(t>=92)sonic=recover;
        }else{
            // Stay on the far side of the Guardian. Never fly back through
            // the falling body when control returns to the player.
            const float back=finalRound()?0.f:ease((t-GuardianRelease)/float(GuardianReturn-GuardianRelease));
            const Vec away=unit(flat(q.returnPoint-bird),-axis);
            const Vec end=bounds(bird+away*22.f+Y*2.1f,false);
            sonic=lerp(q.returnPoint,end,back)+Y*(.165f*std::sin(.058f*t)*(1-back));
            Vec across=cross(Y,axis);
            float sign=dot(across,away)<0?-1.f:1.f;
            float angle=std::atan2(dot(across,away),-dot(axis,away));
            float turn=(angle-Pi*sign)*ease((t-GuardianRelease)/42.f);
            heading=unit((-axis)*std::cos(turn)+across*std::sin(turn),-axis);
        }
        if(wizard())heading=unit(bird-sonic);
        if(t==(wizard()?RoofHit:54)){
            if(wizard()){
                raiseDust(bird,.83f);
                fx(Effect::Wave,flat(bird));
                cue("shockwave",.52f);
            }
            else {
                Vec hands=bird+axis*7.9f,side=cross(Y,axis);
                raiseDust(hands-side*6.55f,.56f);raiseDust(hands+side*6.7f,.57f);
            }
            cue(wizard()?"trial/x29":"trial/g11",.71f);
            // Keep the counter and portrait on the same clock, including the delayed impact.
            if(wizard())contactStop=3;
        }
        if(finalRound()){
            if(t>=(wizard()?224:198))enter(Phase::Results);
        }else if(t>=(wizard()?MageRecover:GuardianReturn)){
            settleDamage();q.restored=0;charges=passHits=guards=0;clearCombo();
            cityCycle();
            if(!wizard())cityBegin(Move::Storm);
        }
    }
    void cityStep(Pad p,Vec old){
        auto &q=city;
        ++q.t;
        if(phase==Phase::Fall){target=bounds(target,wizard());target.y=0;fall(nullptr);return;}
        if(phase==Phase::Arrival){
            if(wizard()){
                if(frame==2)cue("trial/m27",.57f);
                if(frame==85)cue("trial/m05",.69f);
            }else{
                // Move the actual flight root so the rig banks into the dodge
                // and its aura, light and ground shadow all follow the same path.
                bird=Z*guardianEntryZ(float(frame))+Y*cityHeight();
                const float dodge=guardianSidestep(float(frame));
                sonic=citySpawn()+Vec{10.5f,1.4f+2.8f*(1-dodge),1.25f}*dodge;
                travel=sonic-old;
                heading=unit(bird-sonic);
                if(frame==2)cue("trial/g01",.57f);
                if(frame==34){raiseDust({2.67f,0,.50f},1.18f);cue("trial/g19",.85f);cue("impactXL",.53f);}
                if(frame==84)cue("trial/g09",.61f);
                if(frame==112){raiseDust({.33f,0,27.48f+EntryAdvance},1.25f);cue("trial/g10",.85f);cue("slam",.55f);}
                if(frame==128)cue("trial/g24",.62f);
            }
            if(frame>=EnterTime)cityCycle();
            return;
        }
        if(phase==Phase::Rush||phase==Phase::Down){cityFinish();return;}
        sonic=bounds(sonic,wizard());
        if(phase==Phase::Orbit){
            cityHazards(old);
            if(phase!=Phase::Orbit)return;
            if(q.staggerAt>=0 && q.t>=q.staggerAt)cityBegin(Move::Dizzy);
            else if(wizard())mageCycle();else guardianCycle(old);
        }else if(vulnerable()){
            if(q.t==8)cue(wizard()?"trial/m23":"trial/g26",.60f);
            if(wizard())bird.y=cityHeight()-4.65f*ease(q.t/30.f);
            if(tick-tiredStart>=BurnoutTicks){
                clearCombo();charges=0;cityCycle();return;
            }
            if(phase==Phase::Collapse&&frame>=25)enter(Phase::Exposed);
        }
        if(phase==Phase::Fall)return;
        if(guardian()){
            // Resolve after the attack moves, including hit stun and parries.
            separateGuardian(old);
            if(q.stepTicks && q.t==q.stepTicks)q.approach=!guardianReady();
        }else if(!hurt && !copies() && distance()<cityRadius()-1.5f){
            sonic=bounds(bird+unit(sonic-bird,look)*(cityRadius()-1.5f),true);
        }
        if(wizard())look=unit(lerp(look,unit(flat(sonic-bird),look),.15f),look);
        combo(p);
        stormContact(false);
        if(phase==Phase::Rush)cityFinish();
    }

    void nightStep(Pad p, const ArenaCollision *objects)
    {
        if (phase == Phase::Arrival)
        {
            const bool titan = trial == 1;
            sonic.x = 31.f * (1-ease((frame-172.f)/93));
            heading = unit(bird-sonic);
            if (frame == 1 && titan) cue("trial/Titan/fall", .45f);
            if (frame == DropTime)
            {
                cue(titan ? "trial/Titan/land" : "trial/BigMother/land", .74f);
                cue("impactXL", .43f);
                fx(Effect::Wave, {});
                fx(Effect::Landing, {});
            }
            if (frame == TrialRoar + (titan ? 20 : 10))
                cue(titan ? "trial/Titan/roar" : "trial/BigMother/roar", .61f);
            if (frame >= TrialIntro) enter(Phase::Orbit);
        }
        else if (phase == Phase::Orbit)
        {
            sonic = limit(sonic, NightRim);
            const float rim = trialRadius() + 2;
            if (!hurt && distance() < rim) sonic = limit(bird + unit(sonic - bird, Z) * rim, NightRim);
            attackTrial();
            if (phase == Phase::Orbit) combo(p);
        }
        else if (vulnerable())
        {
            if (tick - tiredStart >= BurnoutTicks)
            {
                clearCombo();
                charges = passHits = guards = dives = strikes = 0;
                enter(Phase::Orbit);
                return;
            }
            if (phase == Phase::Collapse && frame >= 20) enter(Phase::Exposed);
            sonic = limit(sonic, NightRim);
            look = unit(lerp(look, unit(flat(sonic - bird), look), .052f));
            combo(p);
        }
        else if (phase == Phase::Rush) nightRush();
        else if (phase == Phase::Down) nightDown(objects);
        else if (phase == Phase::Fall)
        {
            // The snow shelf isn't circular. Trace the actual landing point,
            // including small ledges, instead of using the arena centre.
            if (trial==2 && frame==1 && objects)
            {
                float surface = objects->surfaceTop(target,.35f,12.f);
                waterLanding = surface <= Sea+.08f;
                target.y = waterLanding ? Sea : surface;
            }
            fall(nullptr);
        }
    }
    void advance(Pad p, const ArenaCollision *arena = nullptr)
    {
        soundCount = 0;
        if (phase == Phase::Results)
            return;
        if (canFight(phase)) suppress(p.held);
        if (contactStop)
        {
            // A successful parry freezes time for three ticks. The first
            // counter can be tapped here, but cannot start until release.
            if (canFight(phase) && !hurt && !parry)
                bufferAttacks(p);
            --contactStop;
            return;
        }
        if (!canFight(phase) && releaseTicks) --releaseTicks;
        if (parried)
            --parried;
        travel = {};
        ++tick;
        ++frame;
        for (auto *v : {&parry, &parryAnim, &recover, &invulnerable, &hurt, &hitFlash})
            if (*v)
                --*v;
        Vec old = sonic, oldBird = bird, oldLook = look;
        const bool flying = canFight(phase);
        if (flying || phase == Phase::Recoil)
            view.update(p, unit(bird - sonic, heading));
        if (flying)
            move(p, arena);
        else
            boosted = false;
        if (trial)
        {
            if (cityTrial) cityStep(p, old);
            else nightStep(p, arena);
            gold = (canFight(phase) || phase == Phase::Recoil) ? TitanFlight::readyGlow(gold, charged()) : 0.f;
            updateAnimation();
            return;
        }
        bool circling = phase == Phase::Orbit || phase == Phase::Bank;
        if (circling)
            projectiles(old, arena);
        switch (phase)
        {
        case Phase::Arrival:
            if (frame == 14)
                cue("bird/flap2", .22f);
            if (frame == 52)
                cue("bird/whoosh", .31f);
            if (frame == Roar - RoarLead)
                cue("bird/roar", 1.12f);
            if (frame == Roar)
                cue("shockwave", .72f);
            if (frame >= IntroTime)
                enter(Phase::Ignite);
            break;
        case Phase::Ignite: {
            // Start the retreat on the downstroke. Let the motion turn into
            // the tangent of the orbit without stopping or flipping the body.
            int launch = launchTime();
            float t = float(launch - IgniteTime);
            float progress = ease((launch - 22.f) / (IgniteTime - 22));
            float yaw = orbitRate() * t * progress;
            Vec out = origin * std::cos(yaw) + cross(Y, origin) * std::sin(yaw);
            float height = orbitHeight(t) + 5.f * std::sin(progress * Pi);
            bird = lerp(start, out * Rim + Y * height, progress);
            if (stormTime())
            {
                float key = 50.f * frame / stormTime();
                bird += Y * (5.6f * ease(key / 31.f) * (1 - ease((key - 34.f) / 16)));
            }
            if (stormTime())
                spinWave(arena);
            Vec exit = unit(cross(Y, origin) - origin * .33f);
            float angle = std::atan2(dot(cross(face, exit), Y), dot(face, exit));
            float turn = angle * ease((launch - 33.f) / (IgniteTime - 33)) + yaw;
            look = face * std::cos(turn) + cross(Y, face) * std::sin(turn);
            if (launch == 27)
                cue("bird/flap1");
            if (launch >= IgniteTime)
                enter(Phase::Orbit);
            break;
        }
        case Phase::Orbit: {
            float yaw = std::atan2(origin.x, origin.z) + frame * orbitRate();
            Vec out = radial(yaw);
            bird = out * Rim + Y * orbitHeight(float(frame));
            look = unit(cross(Y, out) - out * .33f);
            if (frame >= orbitTime())
                enter(Phase::Bank);
            break;
        }
        case Phase::Bank:
            bankIn();
            break;
        case Phase::Dive: {
            float f = frame / float(diveTime());
            // Contact is at the front of the model. Reach it continuously
            // instead of warping the body backwards on the impact frame.
            look = unit(sonic - start, look);
            bird = lerp(start, sonic - look * Contact, f * (Entry + (1 - Entry) * f * f));
            if (frame == diveTime() - CameraLead)
            {
                // Pick the open side before the camera starts moving.
                passSide = dot(cross(Y, look), flat(sonic)) < 0 ? -1.f : 1.f;
            }
            if (frame == diveTime())
            {
                ++dives;
                if (parry)
                {
                    ++guards;
                    cue("parry", .74f);
                    fx(Effect::Parry, sonic);
                    parry = 0;
                    parried = 24;
                    contactStop = 3;
                }
                else
                    damage(22, bird - look);
                if (phase != Phase::Fall)
                    enter(lastParry() ? Phase::Recoil : Phase::Turn);
            }
            break;
        }
        case Phase::Turn:
            turn(sonic - old);
            break;
        case Phase::Recoil: {
            // The counter checks the chest first. The wings flare as the
            // remaining lift carries the Phoenix up and the fire dies out.
            float push = 1 - ease(1 - frame / 17.f);
            float rise = ease(frame / 16.f) * (1 - ease((frame - 16.f) / (RecoilTime - 16)));
            bird = lerp(start, target, push) + Y * (2.6f * rise);
            stepBack(ease(frame / 26.f), 10, target.y);
            // Allow a slightly early press. A held button from the dive
            // cannot attack, and the shield must be completely out first.
            if (p.held & Boost) queuedCross = false;
            else if (frame >= RecoilTime - 6 && (p.tap & Cross))
                queuedCross = true;
            if (frame >= RecoilTime)
            {
                enter(Phase::Collapse);
                if (queuedCross)
                    p.tap |= Cross;
                queuedCross = false;
                combo(p);
            }
            break;
        }
        case Phase::Collapse:
        case Phase::Exposed:
            // The window starts when the flames go out. A launched
            // Triangle commits before this deadline and always plays out.
            if (tick - tiredStart >= BurnoutTicks)
            {
                enter(Phase::Ignite);
                break;
            }
            // The collapse is a pose transition. Player control, combo
            // timing and earned charges continue across its final frame.
            if (phase == Phase::Collapse && frame >= CollapseTime)
                enter(Phase::Exposed);
            bird.y = hoverHeight + hover().lift;
            look = unit(lerp(look, unit(flat(sonic - bird)), .055f));
            combo(p);
            break;
        case Phase::Rush:
            rush();
            break;
        case Phase::Down:
            down();
            break;
        case Phase::Fall:
            fall(arena);
            break;
        case Phase::Results:
            break;
        }
        if (circling && phase != Phase::Fall)
            orbitContact(old, oldBird, oldLook);
        if (flying && canFight(phase) && !vulnerable())
        {
            combo(p);
        }
        airspeed += (len(bird - oldBird) - airspeed) * .18f;
        featherPhase = std::fmod(featherPhase + .088f + .05f * std::min(airspeed, 2.5f), 2 * Pi);
        airflow[tick & 15] = look;
        if (phase == Phase::Orbit)
        {
            int stroke = frame % wingPeriod();
            if (stroke == 2 * pairInterval())
                cue("bird/flap2", .31f);
            if (frame / wingPeriod() < volleys() && stroke % pairInterval() == 0)
            {
                int pair = stroke / pairInterval() - 2;
                int first = finalRound() ? 0 : 1;
                if (pair >= first && pair < first + 3 + round)
                    fire(pair, frame / wingPeriod(), pair == first);
            }
        }
        // Advance once per simulation tick, including the first connected
        // slash. Triangle spends the glow immediately, as in the shield fight.
        gold = (canFight(phase) || phase == Phase::Recoil) ? TitanFlight::readyGlow(gold, charged()) : 0.f;
        updateAnimation();
    }
};

// Windows trials only. Repay a partial late frame over subsequent
// deadlines without turning one long frame into a burst of short ones.
struct TrialCadence
{
    static constexpr std::int64_t Period = 1000000000 / 60;
    std::int64_t last = 0, late = 0;
    std::int64_t advance(std::int64_t now)
    {
        const auto interval = now - last;
        const auto previous = last;
        last = now;
        if (!previous || interval <= 0 || interval >= 2 * Period)
            late = 0;
        else
            late = std::max<std::int64_t>(0, late + interval - Period);
        // Once a full simulation step has fallen due, let it catch up.
        if (late >= Period * 85 / 100)
            late = 0;
        return std::min<std::int64_t>(late, 750000);
    }
};

struct Session
{
    Fight fight{};
    unsigned previous = 0, edges = 0;
    std::array<unsigned, 2> followUps{};
    static constexpr double HalfTick = .5 * TitanFlight::StepWindow::Tick;
    double accumulator = HalfTick;
    bool japanese = false;
    void suspend(unsigned buttons)
    {
        previous = buttons;
        edges = 0;
        followUps = {};
        accumulator = HalfTick;
    }
    template <class Audio>
    void update(Pad pad, double dt, Audio &audio, const ArenaCollision *arena = nullptr, bool pacedTrial = false)
    {
        if ((pad.held & Blur) || fight.phase == Phase::Results)
        {
            suspend(pad.held);
            return;
        }
        // Two polls before one tick are distinct presses. Keep XXO in
        // order, ignoring only a true simultaneous X + O on one poll.
        const unsigned pressed = pad.held & ~previous;
        constexpr unsigned melee = TitanFlight::MeleeButtons;
        edges = TitanFlight::Combat::filter(edges | (pressed & ~melee), pad.held);
        if (pad.held & Boost)
            followUps = {};
        else if (const unsigned button = pressed & melee; button && button != melee)
        {
            if (!(edges & melee)) edges |= button;
            else if (!followUps[0]) followUps[0] = button;
            else if (!followUps[1]) followUps[1] = button;
        }
        previous = pad.held;
        const double elapsed = std::clamp(dt, 0., .1);
        accumulator += elapsed;
        // Use the one-presentation tolerance while the limiter recovers.
        // The accumulator above always receives the full elapsed time.
        constexpr double tick = TitanFlight::StepWindow::Tick;
        bool recovering = pacedTrial && fight.trial && elapsed > tick && elapsed < 2 * tick;
        const TitanFlight::StepWindow window(recovering ? tick : elapsed);
        double due = window.first();
        while (accumulator >= due)
        {
            due = window.next();
            pad.tap = edges;
            pad.followUps = followUps;
            edges = 0;
            followUps = {};
            fight.advance(pad, arena);
            if (!fight.tick)
                audio.reset();
            for (int i = 0; i < fight.soundCount; i++)
                audio.play(fight.sounds[i], japanese);
            accumulator -= TitanFlight::StepWindow::Tick;
        }
    }
};
} // namespace Phoenix
