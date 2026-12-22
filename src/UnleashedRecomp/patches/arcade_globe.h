#pragma once
#include <algorithm>
#include <array>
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

    inline std::array<float, 4> sunPosition(Angles angles, float radius)
    {
        const float pitch = angles.pitch * Radians, yaw = angles.yaw * Radians;
        const float c = std::cos(pitch), s = std::sin(pitch);
        // Native orbit radius is 23. Shift the sun a little across the sky
        // while the camera turns. Never project it under the menu rails.
        const float lift = (radius + 23.f) * .197f;
        const float side = (radius + 23.f) * .062f * std::sin(yaw);
        const float axis = -radius * c + lift * s;
        return {axis * std::sin(yaw) + side * std::cos(yaw), radius * s + lift * c,
                axis * std::cos(yaw) - side * std::sin(yaw), 0.f};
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
