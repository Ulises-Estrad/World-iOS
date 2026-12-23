#pragma once
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace TitanMix
{
using Bank = std::map<std::string, std::vector<short>, std::less<>>;

inline constexpr const char* triangleTake(unsigned index)
{
    return index % 2 ? "triangle_growl" : "triangle";
}

struct Cue
{
    const std::vector<short> *samples;
    bool voice;
};

// The bank persists between attempts. Resolve the current voice option on
// the gameplay thread, never in the audio callback or just at first load.
inline Cue selectCue(const Bank &bank, std::string_view name, bool japanese)
{
    // Suppress only Super Sonic's hurt takes before language fallback.
    // Losing rings, shield impacts and attack effort use separate cues.
    if (name=="hurt1" || name=="hurt2" || name=="ja/hurt1" || name=="ja/hurt2")
        return {nullptr, true};
    static constexpr std::string_view voices[] = {
        "ja/punch1", "ja/punch2", "ja/kick1", "ja/kick2",
        "ja/triangle", "ja/triangle_growl"
    };
    bool voice = false;
    for (auto key : voices)
    {
        if (key.substr(3) != name) continue;
        voice = true;
        if (japanese)
        {
            auto localized = bank.find(key);
            if (localized != bank.end() && localized->second.size() >= 2)
                return {&localized->second, true};
        }
        break;
    }
    auto original = bank.find(name);
    return {original == bank.end() ? nullptr : &original->second, voice};
}
}
