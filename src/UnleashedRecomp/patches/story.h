#pragma once
#include <atomic>
#include <algorithm>
#include <cstdint>
#include <string_view>

namespace Story {
enum class Movie : unsigned { None, Fleet, Awakening, Colossus, Perfect };
inline std::atomic<Movie> requested{Movie::None};
inline std::atomic_bool ranGaia{false};
inline bool openingShown = false;

inline void title() {
    if (!openingShown) {
        openingShown = true;
        requested = Movie::Fleet;
    }
}

inline void select(std::string_view sequence) {
    ranGaia = false;
    if (sequence == "GoToDarkGaia")
        requested = Movie::Colossus;
}

// Only a run-to-shield transition belongs to Dark Gaia. The direct Super
// Sonic missions, a respawn and a reload also open the shield archive.
inline void stage(std::string_view name, bool run, bool shield) {
    if (run) ranGaia = true;
    if (shield && ranGaia.exchange(false))
        requested = Movie::Perfect;
    if (name == "WorldMap") ranGaia = false;
}

struct SkipHold {
    bool armed = false;
    bool holding = false;
    double seconds = 0;
    bool update(bool down, double delta) {
        if (!down) {
            armed = true;
            holding = false;
            seconds = 0;
        } else if (armed) {
            if (holding) seconds += std::clamp(delta, 0., .1);
            holding = true;
        }
        return seconds >= 1.0 - 1.e-9;
    }
};

// Fixed cutoffs for the dedicated Apotos Act 5 mission. The guest uses
// five inclusive comparisons, with E for a score below the D threshold.
template <typename Table>
inline void act5Ranks(Table& table) {
    table.SRank = 140000;
    table.ARank = 120000;
    table.BRank = 100000;
    table.CRank = 80000;
    table.DRank = 60000;
}

void playPending();
bool paint();
bool mix(float* samples, unsigned frames, unsigned channels);
}
