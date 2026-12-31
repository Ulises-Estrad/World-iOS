#pragma once
#include <atomic>
#include <algorithm>
#include <cstdint>
#include <string>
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

// The shield can be loaded again on Restart or death. Retire the entrance
// card at the next loading transition only if it actually appeared.
enum class Title { Off, Ready, Showing, Retired };
inline std::atomic<Title> gaiaTitle{Title::Off};
inline bool hideGaiaTitle() {
    auto expected = Title::Ready;
    gaiaTitle.compare_exchange_strong(expected, Title::Showing);
    return expected == Title::Retired;
}
inline void loadingStarted() {
    auto expected = Title::Showing;
    gaiaTitle.compare_exchange_strong(expected, Title::Retired);
}

// Stage music starts at the end of the native loading job, before the PDA
// closes. Hold its start command until the movie returns. Match only the
// current controller and invalidate the command on a native stop/reload.
struct StageMusic {
    std::atomic<unsigned> owner{0};
    std::atomic<Movie> waiting{Movie::None};

    bool defer(unsigned id, Movie film, bool running) {
        if (film != Movie::Perfect && !(film == Movie::Colossus && running))
            return false;
        waiting = film;
        owner = id;
        return true;
    }
    void cancel(unsigned id) {
        owner.compare_exchange_strong(id, 0);
    }
    void returned(Movie film) {
        if (film != Movie::None) waiting.compare_exchange_strong(film, Movie::None);
    }
    bool take(unsigned id, bool loading) {
        return id && !loading && waiting == Movie::None && owner == id &&
               owner.compare_exchange_strong(id, 0);
    }
};
inline StageMusic stageMusic;



// The retail story changes to a Plain document for its movie sequence.
// Insert that same boundary before the Action command. Keep the original
// flags, stage parameters and score table intact, using only comment space.
inline bool prepare(std::string_view name, char* bytes, size_t size) {
    if (name != "SR_EnterDarkGaia1st.seq.xml" && name != "SR_EnterDarkGaia2nd.seq.xml")
        return false;
    std::string xml(bytes, size);
    if (xml.find("<StageType>Plain</StageType>") != xml.npos) return false;
    for (auto pos = xml.find("<!--"); pos != xml.npos; pos = xml.find("<!--", pos)) {
        const auto end = xml.find("-->", pos + 4);
        if (end == xml.npos) return false;
        xml.erase(pos, end + 3 - pos);
    }
    const auto action = xml.find("<StageType>Action</StageType>");
    const auto start = xml.rfind("<SequenceUnit>", action);
    if (action == xml.npos || start == xml.npos) return false;
    xml.insert(start, "<SequenceUnit><type>ChangeStage</type><param><StageType>Plain</StageType>"
                      "<CountryName>EggManLand</CountryName></param></SequenceUnit>");
    if (xml.size() > size) return false;
    std::fill(std::copy(xml.begin(), xml.end(), bytes), bytes + size, ' ');
    return true;
}

inline void title() {
    if (!openingShown) {
        openingShown = true;
        requested = Movie::Fleet;
    }
}

inline void select(std::string_view sequence) {
    ranGaia = false;
    gaiaTitle = sequence == "GoToDarkGaia" ? Title::Ready : Title::Off;
    nextStage = sequence == "GoToDarkGaia" ? Movie::Colossus : Movie::None;
}

// Only a run-to-shield transition belongs to Dark Gaia. The direct Super
// Sonic missions, a respawn and a reload also open the shield archive.
inline void stage(std::string_view name, bool run, bool shield) {
    if (run) ranGaia = true;
    if (shield && ranGaia.exchange(false))
        nextStage = Movie::Perfect;
    if (name == "WorldMap") {
        gaiaTitle = Title::Off;
        ranGaia = false;
        nextStage = Movie::None;
    }
}

inline void loadingFinished(bool plain = false) {
    // Only an empty document can consume these before the action archive
    // opens. A retry still has its stage name and never replays a film.
    if (plain && gaiaTitle != Title::Off) {
        auto intro = Movie::Colossus;
        if (!ranGaia && nextStage.compare_exchange_strong(intro, Movie::None)) {
            requested = Movie::Colossus;
            return;
        }
        if (ranGaia.exchange(false)) {
            nextStage = Movie::None;
            requested = Movie::Perfect;
            return;
        }
    }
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
