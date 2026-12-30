#pragma once
#include <algorithm>
#include <cmath>
#include <numbers>
#include <cstdint>

namespace ArcadeGlobe
{
    // 82486258 scales both orbit angles by the retail camera's 3.14 / 180.
    inline constexpr float Radians = 3.14f / 180.f;
    inline constexpr float Turn = 2.f * std::numbers::pi_v<float> / Radians;
    struct Angles
    {
        float pitch = 90.f, yaw = 0.f;
        bool valid() const { return std::abs(pitch) <= 80.f && std::isfinite(yaw); }
    };

    inline Angles direction(float x, float y, float z)
    {
        const float radius = std::hypot(x, z);
        if (!std::isfinite(radius) || !std::isfinite(y) || radius < .001f) return {};
        return {std::clamp(-std::atan2(y, radius) / Radians, -80.f, 80.f), std::atan2(x, z) / Radians};
    }

    inline constexpr unsigned Eggmanland = 8;

    // A view along the marker normal lines the floating piece up exactly
    // with its socket. Look up from a little to the side instead. Keep the
    // real marker for projection, independent of this framing offset.
    inline Angles frameCountry(Angles marker, unsigned country)
    {
        if (country == Eggmanland && marker.valid())
        {
            marker.pitch = std::min(80.f, marker.pitch + 26.f);
            marker.yaw += 18.f;
        }
        return marker;
    }

    // The globe has a radius of five units at a distance of 23 with a
    // 45 degree vertical field of view. Project into native 1280x720 CSD
    // coordinates. A far-side pin must not show through the globe.
    struct Pin
    {
        int16_t x = 0, y = 0;
        uint8_t alpha = 0, country = 9;
        uint16_t padding = 0;
    };
    static_assert(sizeof(Pin) == 8);

    inline Pin project(Angles view, Angles target, unsigned country, float distance)
    {
        if (!view.valid() || !target.valid() || country >= 9 ||
            !std::isfinite(distance) || distance <= 5.f) return {};
        const float turn = (target.yaw - view.yaw) * Radians;
        const float a = view.pitch * Radians, b = target.pitch * Radians;
        const float along = std::cos(turn) * std::cos(b);
        const float forward = along * std::cos(a) + std::sin(a) * std::sin(b);
        const float limb = 5.f / distance;
        if (forward <= limb) return {};
        const float scale = (5.f * 869.117f) / (distance - 5.f * forward);
        const float x = std::sin(turn) * std::cos(b) * scale;
        const float y = (std::sin(b) * std::cos(a) - along * std::sin(a)) * scale;
        // Fade near the limb or a panel, never slide the flag to a false position.
        const float opacity = std::clamp(std::min({(forward - limb) * 4.f,
            (171.f - std::abs(x)) / 21.f, (199.f + y) / 28.f}), 0.f, 1.f);
        return {int16_t(std::round(640.f + x)), int16_t(std::round(360.f + y)),
                uint8_t(std::round(opacity * 255.f)), uint8_t(country)};
    }

    struct Eye
    {
        float x, y, z;
        Angles angles() const { return direction(x, y, z); }
    };

    // Move from the connection shot to the country while the map reopens.
    // Both cameras look at the origin. Interpolating an arc keeps the globe
    // the right size, even for a turn across the longitude seam.
    struct ReturnOrbit
    {
        Angles start{};
        float radius = 0, elapsed = 0;

        Eye advance(Eye eye, Angles goal, float distance, float dt)
        {
            if (!goal.valid() || !std::isfinite(distance) || distance <= 5.f ||
                !std::isfinite(dt) || dt <= 0.f) return eye;
            if (!start.valid())
            {
                start = eye.angles();
                if (!start.valid()) return eye;
                radius = std::hypot(eye.x, eye.y, eye.z);
            }
            const float pitch = goal.pitch - start.pitch;
            const float yaw = std::remainder(goal.yaw - start.yaw, Turn);
            const float duration = std::clamp(std::hypot(pitch, yaw) / 60.f, 1.45f, 2.75f);
            elapsed += std::min(dt, .05f);
            const float t = std::min(1.f, elapsed / duration);
            const float blend = t * t * (3.f - 2.f * t);
            const float a = (start.pitch + pitch * blend) * Radians;
            const float b = (start.yaw + yaw * blend) * Radians;
            const float r = radius + (distance - radius) * blend;
            return {r * std::cos(a) * std::sin(b), -r * std::sin(a), r * std::cos(a) * std::cos(b)};
        }
    };

    struct Orbit
    {
        Angles target{};
        float latitudeSpeed = 0, longitudeSpeed = 0, destination = 0;

        Angles advance(Angles current, Angles next, float dt)
        {
            if (!next.valid() || !current.valid() || !std::isfinite(dt) || dt <= 0) return current;
            // Pick a longitude once per selection. Keep the moving camera's
            // velocity, even when a tap reverses direction near the date line.
            if (next.pitch != target.pitch || next.yaw != target.yaw)
            {
                destination = current.yaw + std::remainder(next.yaw - current.yaw, Turn);
                target = next;
            }
            // Critically damped spring, capped as a vector so a diagonal trip
            // is no faster than a horizontal one. Ignore long loading stalls.
            constexpr float frequency = 5.6f, speed = 72.f;
            dt = std::min(dt, 1.f / 20.f);
            const float dp = next.pitch - current.pitch, dy = destination - current.yaw;
            const float length = std::hypot(dp, dy);
            const float limit = 2.f * speed / frequency;
            const float accel = frequency * frequency * std::min(1.f, limit / std::max(.001f, length));
            const float step = (1.f - std::exp(-2.f * frequency * dt)) / (2.f * frequency);
            auto integrate = [&](float delta, float &velocity) {
                const float prior = velocity;
                velocity += (accel * delta - 2.f * frequency * prior) * step;
                return .5f * (prior + velocity) * dt;
            };
            current.pitch = std::clamp(current.pitch + integrate(dp, latitudeSpeed), -80.f, 80.f);
            current.yaw += integrate(dy, longitudeSpeed);
            if (length < .002f && std::hypot(latitudeSpeed, longitudeSpeed) < .01f)
            {
                current = {next.pitch, destination};
                latitudeSpeed = longitudeSpeed = 0;
            }
            return current;
        }
    };
}
