#pragma once
#include "titan_voice.h"
#include <algorithm>
#include <cmath>

namespace SuperImpact
{
// Prepare four player-only cues once at 48 kHz. Keep the original clips for
// enemy blows, stage landings and props. No DSP or extra voice at mix time.
inline void prepare(TitanMix::Bank &bank)
{
    auto layer = [&](const char *key, const char *body, int trimMs, float attack,
                     float tail, float edge, int releaseMs) {
        auto source = bank.find(body);
        if (source == bank.end() || bank.contains(key)) return;
        const bool jab = std::string_view(body) == "impactS";
        const auto snap = bank.find(jab ? "impactL" : "impactS");
        const auto &dry = source->second;
        const size_t trim = 48 * trimMs, offset = 48 * (jab ? 5 : 15);
        if (dry.size() / 2 <= trim + 96 || snap == bank.end() || snap->second.size() / 2 <= offset)
        {
            bank.emplace(key, dry);
            return;
        }
        const auto &top = snap->second;
        auto &hit = bank[key];
        hit.resize(dry.size() - 2 * trim);
        for (size_t i = 0; i < hit.size() / 2; ++i)
        {
            const float ms = float(i) / 48.f;
            const float u = std::clamp((ms - 20.f) / (releaseMs - 20.f), 0.f, 1.f);
            const float weight = 1.f - u * u * (3.f - 2.f * u);
            // The short ramp avoids a click at the trimmed onset. Let the
            // original pitched tail through after the initial contact.
            const float ramp = std::min(ms / 1.1f, 1.f);
            for (unsigned channel = 0; channel < 2; ++channel)
            {
                const size_t j = 2 * i + channel;
                const float sample = dry[j + 2 * trim] * (tail + weight * (attack - tail));
                const float accent = j + 2 * offset < top.size() ? top[j + 2 * offset] * edge : 0.f;
                hit[j] = short(std::clamp(ramp * (sample + weight * accent), -32767.f, 32767.f));
            }
        }
    };
    layer("super/jab",   "impactS",  14, 1.42f, .90f, .55f, 78);
    layer("super/kick",  "impactL",   6, 1.41f, .77f, .64f, 94);
    layer("super/heavy", "impactXL", 11, 1.58f, .84f, .85f, 111);
    layer("super/slam",  "slam",      9, 1.16f, .85f, .94f, 116);
}

enum class Weight { Jab, Kick, Flurry, Pass, Heavy, Finish };
struct Offset { float x = 0, y = 0; };

// Reference pixels at 720p. Sample from the simulation tick, never the render
// count. Contact stop, frame skips and a second render pass share one clock.
struct Pulse
{
    int tick = -100;
    Weight weight = Weight::Jab;
    int side = 1;

    Offset offset(int now, float aspect) const
    {
        const int age = now - tick;
        if (age < 0 || age >= 18 || !(aspect > 0.f)) return {};
        struct Shape { float pixels, angle; int span; };
        static constexpr Shape shapes[] = {
            {9.5f, .42f, 7}, {17.f, -.99f, 12}, {6.5f, -.43f, 5},
            {14.f, .71f, 10}, {19.f, -.88f, 13}, {26.f, -1.18f, 18}
        };
        const auto &shape = shapes[int(weight)];
        if (age >= shape.span) return {};
        const float envelope = 1.f - float(age) / shape.span;
        const float power = shape.pixels * envelope * envelope / 360.f;
        const float u = std::cos(.96f * age), v = .22f * std::sin(1.29f * age);
        const float x = std::cos(shape.angle), y = std::sin(shape.angle);
        return {side * power * (x * u + y * v) / aspect, power * (y * u - x * v)};
    }
};
}
