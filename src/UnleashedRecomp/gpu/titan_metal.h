#pragma once
#include <cstdint>

namespace TitanMetal
{
// One sample per second of uninterrupted shield play. Ignore an isolated
// hitch. Require sustained headroom before restoring the optional blur pass.
struct ShieldBlurBudget
{
    unsigned slow = 0, recovered = 0;
    bool skip = false;

    bool update(bool shieldPlay, int limit, double fps, double gpuMs)
    {
        if (!shieldPlay || limit != 60)
        {
            *this = {};
            return false;
        }
        if (!skip)
        {
            slow = (fps < 54.0 && gpuMs >= 15.0) ? slow + 1 : 0;
            if (slow >= 2) { skip = true; slow = 0; }
        }
        else
        {
            recovered = (fps >= 58.0 && gpuMs > 0.0 && gpuMs <= 12.0) ? recovered + 1 : 0;
            if (recovered >= 5) { skip = false; recovered = 0; }
        }
        return skip;
    }
};

// A CAMetalDrawable is a presentation target. The attack smear needs a readable
// texture, even at default brightness with no aspect ratio conversion.
constexpr bool needsIntermediate(bool displayTransform, bool titanActive)
{
    return displayTransform || titanActive;
}

// The fight can begin after a command list has already selected its target.
// Never blit from a drawable, the suspended-window placeholder, or a stale
// intermediate from before a resize. Only this frame's smear is optional.
template<class Texture>
constexpr const Texture* attackSource(const Texture* active, const Texture* intermediate,
    std::uint32_t width, std::uint32_t height, std::uint32_t storedWidth, std::uint32_t storedHeight)
{
    return active && active == intermediate && width && height &&
           width == storedWidth && height == storedHeight ? intermediate : nullptr;
}
}
