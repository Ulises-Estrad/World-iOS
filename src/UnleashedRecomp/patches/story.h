#pragma once
#include <atomic>
#include <algorithm>
#include <cstdint>
#include <string_view>

namespace Story {
enum class Movie : unsigned { None, Fleet, Awakening, Colossus, Perfect };
inline std::atomic<Movie> requested{Movie::None};
// File opens can occur on a loader thread while the map or previous
// stage still owns the screen. Only a finished loading transition may
// release a stage movie to the presentation thread.
inline std::atomic<Movie> nextStage{Movie::None};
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
    nextStage = sequence == "GoToDarkGaia" ? Movie::Colossus : Movie::None;
}

// Only a run-to-shield transition belongs to Dark Gaia. The direct Super
// Sonic missions, a respawn and a reload also open the shield archive.
inline void stage(std::string_view name, bool run, bool shield) {
    if (run) ranGaia = true;
    if (shield && ranGaia.exchange(false))
        nextStage = Movie::Perfect;
    if (name == "WorldMap") {
        ranGaia = false;
        nextStage = Movie::None;
    }
}

inline void loadingFinished() {
    Movie m = nextStage.load();
    if (m == Movie::None || (m == Movie::Colossus && !ranGaia)) return;
    if (nextStage.compare_exchange_strong(m, Movie::None)) requested = m;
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

Movie playPending();
bool drawMovie();
bool mix(float* samples, unsigned frames, unsigned channels);
}
