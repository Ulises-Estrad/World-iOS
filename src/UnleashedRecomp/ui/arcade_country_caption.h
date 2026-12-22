#pragma once
#include <patches/arcade_globe.h>
#include <atomic>
#include <cstddef>
#include <cstdint>

struct ArcadeCountryCaption
{
    static constexpr float StageOffset = -242.f, GuideOffset = 162.f;
    static inline std::atomic<ArcadeGlobe::Pin> marker{ArcadeGlobe::Pin{}};
    static inline std::atomic<unsigned> country{0};
    static inline std::atomic<int> direction{1};
    static inline std::atomic<bool> timeOnly{false};
    static void SetVisible(bool visible);
    static bool Visible();
    static void Prepare(std::uint8_t *dds, std::size_t size);
    struct Quad { float x,y,w,h,u,v,du,dv; ArcadeGlobe::Pin pin{}; };
    static bool Layout(bool flag, Quad &quad);
};