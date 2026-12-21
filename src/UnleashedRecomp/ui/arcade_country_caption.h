#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>

struct ArcadeCountryCaption
{
    static inline std::atomic<unsigned> country{0};
    static inline std::atomic<int> direction{1};
    static inline std::atomic<bool> timeOnly{false};
    static void SetVisible(bool visible);
    static void Prepare(std::uint8_t *dds, std::size_t size);
    struct Quad { float x,y,w,h,u,v,du,dv; };
    static bool Layout(bool flag, Quad &quad);
};