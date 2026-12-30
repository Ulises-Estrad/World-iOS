#pragma once
#include "super_records.h"
#include <atomic>
#include <cstdint>
#include <mutex>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

namespace PhoenixRoute
{
inline constexpr char resultBank[] = "bgm_sys_result";

// Only the courtyard is visible on this route. These emitters belong to
// the shield arena that supplies the player, clock and Results director.
inline constexpr bool hiddenArenaEffect(std::string_view name)
{
    return name.starts_with("boss_dg1_map_") || name == "boss_dg2_barrier_open" ||
           name == "boss_dg2_barrier_close";
}

// The sound manager owns two vectors of guest shared_ptrs. The package
// and its cue sheet must both still be registered on this stage. A retry
// may rebuild either vector, so never retain a pointer across frames.
inline bool hasResultBank(std::uint32_t manager, const auto &read, const auto &matches)
{
    auto contains = [&](std::uint32_t table, std::uint32_t nameOffset) {
        if (!table)
            return false;
        auto first = read(table + 16), last = read(table + 20);
        if (!first || last < first || (last - first) % 8 != 0)
            return false;
        for (auto slot = first; slot != last; slot += 8)
            if (auto entry = read(slot); entry && matches(read(entry + nameOffset)))
                return true;
        return false;
    };
    return contains(manager, 4) && contains(read(manager + 4), 16);
}

// The native Results row shows hundredths, truncating the fraction.
// Each listed last hundredth belongs to the faster rank. Keep the cut
// at the next displayed step (e.g. 2:00.01 is A).
inline constexpr std::uint32_t timeRank(float seconds)
{
    return SuperRecords::grade(seconds);
}
inline constexpr std::string_view sequence = "GoToChinaBoss";
inline constexpr unsigned trialFor(std::string_view seq)
{
    return seq == "GoToMykonosETF" ? 1 : seq == "GoToSnowETF" ? 2 :
           seq == "GoToNYETF" ? 4 : seq == "GoToPetraBoss" ? 8 : 0;
}
inline std::atomic<unsigned> trial{0}, trialCatalog{0}, trialSequences{0};
inline bool trialsInstalled(const std::filesystem::path &root, unsigned route = 1)
{
    std::ifstream pack(root / (route >= 4 ? "SoloGaia/Duel.bin" : "SoloGaia/Night.bin"), std::ios::binary);
    char magic[4]{};
    return pack.read(magic, 4) && std::memcmp(magic, "NGT1", 4) == 0;
}
// Suppress the host perspective while the first Phoenix frame is loading.
// Selection persists through Results, but this flag ends with the handoff.
inline std::atomic_bool awaitingScene{false};
// The native time_count scene is submitted by the game thread. The video
// thread draws both gauges later in the same frame.
enum class Hud { Intro, AwaitTimer, Visible };
inline std::atomic<Hud> hud{Hud::Intro};
inline std::atomic_bool selected{false}, catalogReady{false}, sequenceReady{false};

// SceneEffect belongs to the guest's post-processing pipeline. Cache the
// compact Chun-Nan settings at catalog validation, before the loader thread
// opens the Super Sonic host archive.
inline std::mutex profileLock;
inline std::string sceneProfile;

// Only edit the resident XML. Keep the slot size, archive offsets and original data on disk.
inline bool replace(char *address, size_t size, std::string_view value)
{
    if (value.size() > size)
        return false;
    std::memcpy(address, value.data(), value.size());
    std::memset(address + value.size(), ' ', size - value.size());
    return true;
}
// The English World Map text is composed of font indices in three
// consecutive cells. Reuse the night-act records and their style runs.
// The DLC atlas inserts two glyphs before the upper-case letters.
inline void trialLabels(char *bytes, size_t size, bool snow, bool master = false)
{
    const std::string_view file(bytes, size);
    auto start = file.find(master ? "M_NYCity_N1@" : snow ? "M_Snow_N1@@@" : "M_Mykonos_N1");
    if (start == file.npos || size - start < 460) return;
    auto read = [&](size_t pos) {
        auto p = reinterpret_cast<unsigned char *>(bytes + pos);
        return (unsigned(p[0]) << 24) | (unsigned(p[1]) << 16) | (unsigned(p[2]) << 8) | p[3];
    };
    if (read(start + 12) != 3 || file.substr(start+20,8) != "NameTag@" ||
        read(start+28) != 5 || read(start+36) != 0x10f || read(start+40) != 0x114)
        return;
    unsigned capital = read(start+32);
    if (capital != 0x12c && capital != 0x12a) return;
    // Check the total size and format before changing any of the cells.
    const unsigned explanation = snow ? 18 : 17;
    size_t first = start + 28, next = first + 116, last = next + 92 + 4 * explanation;
    if (file.substr(next-12,11) != "Explanation" || read(next) != explanation ||
        file.substr(last-8,8) != "Worldmap" || read(last) != 18) return;
    std::string result;
    auto word = [&](unsigned v) {
        for (int k = 24; k >= 0; k -= 8) result += char(v >> k);
    };
    auto field = [&](size_t offset, std::initializer_list<unsigned> glyphs, unsigned width, size_t extra) {
        word(width);
        for (unsigned glyph : glyphs) word(glyph);
        for (size_t i = glyphs.size(); i < width; ++i) word(0x10c);
        size_t fmt = offset + 4 + 4 * read(offset);
        if (read(fmt) != 4) return;
        word(4);
        for (int k = 0; k < 4; ++k)
        {
            word(0); word(width - 1);
            result.append(bytes + fmt + 12 + 16*k, 8);
        }
        result.append(bytes + fmt + 68, 8 + extra);
    };
    const unsigned B = capital == 0x12c ? 0x130 : 0x12f, T = B - 2;
    if (master)
    {
        field(first,{280,265,259,276,258,275},6,16);
        field(next,{B,258,265,276,268,276,264,258,268,280,265,259,276,258,275,293},17,12);
        field(last,{B,258,265,276,268,276,264,258,0,280,265,259,276,258,275,293},18,0);
    }
    else if (snow)
    {
        field(first,{B,270,267,268,280,261,276,264,258,275},10,16);
        field(next,{B,258,265,276,268,280,261,276,264,258,275,293},13,12);
        field(last,{B,258,265,276,268,B,270,267,0,280,261,276,264,258,275,293},18,0);
    }
    else
    {
        field(first,{T,270,276,265,266},5,16);
        field(next,{B,258,265,276,268,T,270,276,265,266,293},17,12);
        field(last,{B,258,265,276,268,T,270,276,265,266,293},18,0);
    }
    if (result.size() == last + 152 - first)
        std::memcpy(bytes + first,result.data(),result.size());
}
inline void prepare(std::string_view filename, char *bytes, size_t size)
{
    const std::string_view xml(bytes, size);
    if (filename == "StageList_list.fco")
    {
        trialLabels(bytes,size,false);
        trialLabels(bytes,size,true);
        trialLabels(bytes,size,true,true);
        return;
    }
    if (filename == "SceneEffect.prm.xml" && selected &&
        xml.find("<ms_FocusNearFarRange.z>2100</ms_FocusNearFarRange.z>") != xml.npos &&
        xml.find("<ms_BloomScale>0.8</ms_BloomScale>") != xml.npos &&
        xml.find("<ms_FarNearScale.x>8000</ms_FarNearScale.x>") != xml.npos)
    {
        std::lock_guard lock(profileLock);
        if (!sceneProfile.empty())
            replace(bytes, size, sceneProfile);
        return;
    }
    if (filename == "StageList.xml")
    {
        // Reuse the original country-specific groups so scoring stays
        // separate from daytime acts. The source night entries remain intact.
        auto insertTrial = [&](std::string country, std::string seq, std::string group, bool boss = false) {
            auto region = xml.find("<" + country + ">");
            auto end = xml.find("</" + country + ">", region);
            auto start = xml.find("<day>", region), stop = xml.find("</day>", region);
            auto one = xml.find("</day1>", region);
            if (start >= one || one >= stop || stop >= end || end == xml.npos)
                return;
            auto day = xml.substr(start, stop - start);
            if (day.find(seq) != day.npos || day.find("<dayBoss>") != day.npos)
                return;
            const std::string row =
                "<dayBoss><main><SeqId>" + seq + "</SeqId><GroupId>M_" + group +
                "</GroupId><PicIndex>8</PicIndex><ClearFlag>bFlag_StgClear_" + group +
                "</ClearFlag><AreaNo>" + (boss ? "8" : "4") + "</AreaNo><MissionNo>0</MissionNo>"
                "<MaxSunMedalNum>0</MaxSunMedalNum><MaxMoonMedalNum>0</MaxMoonMedalNum></main></dayBoss>";
            std::string compact;
            for (size_t i = 0; i < day.size();)
            {
                char ch = day[i++];
                compact += ch;
                if (ch != '>') continue;
                if (start + i == one + 7) compact += row;
                auto next = day.find_first_not_of(" \r\n\t", i);
                if (next != day.npos && day[next] == '<') i = next;
            }
            if (compact.find(row) != compact.npos && replace(bytes + start, day.size(), compact))
                trialCatalog.fetch_or(trialFor(seq));
        };
        insertTrial("Mykonos", "GoToMykonosETF", "Mykonos_N1");
        insertTrial("Snow", "GoToSnowETF", "Snow_N1");
        insertTrial("NewYork", "GoToNYETF", "NYCity_N1");
        insertTrial("Petra", "GoToPetraBoss", "PetraCapital_B1", true);
        auto china = xml.find("<China>");
        if (china == xml.npos)
            return;
        auto end = xml.find("</China>", china);
        auto day = xml.find("<day>", china), stop = xml.find("</day>", china);
        auto first = xml.find("</day1>", china);
        if (day >= first || first >= stop || stop >= end || end == xml.npos)
            return;
        auto original = xml.substr(day, stop - day);
        if (original.find("GoToChinaAction") == xml.npos || original.find("GoToChinaBoss") != xml.npos)
            return;
        if (xml.substr(stop, end - stop).find("<GroupId>M_China_B1</GroupId>") == xml.npos)
            return;
        // The Arcade list always asks for daytime. Retain all acts, time trials and DLC
        // identifiers, and add a sibling dayBoss with the original localized Phoenix key.
        constexpr std::string_view row =
            "<dayBoss><main><SeqId>GoToChinaBoss</SeqId><GroupId>M_China_B1</GroupId>"
            "<PicIndex>8</PicIndex><ClearFlag>bFlag_StgClear_China_B1</ClearFlag>"
            "<AreaNo>8</AreaNo><MissionNo>0</MissionNo><MaxSunMedalNum>0</MaxSunMedalNum>"
            "<MaxMoonMedalNum>0</MaxMoonMedalNum></main></dayBoss>";
        std::string compact;
        for (size_t i = 0; i < original.size();)
        {
            char c = original[i++];
            compact += c;
            if (c != '>')
                continue;
            if (day + i == first + 7)
                compact += row;
            auto next = original.find_first_not_of(" \r\n\t", i);
            if (next != original.npos && original[next] == '<')
                i = next;
        }
        if (compact.find(row) != compact.npos && replace(bytes + day, original.size(), compact))
            catalogReady = true;
    }
    constexpr std::string_view suffix=".seq.xml";
    const auto slot = filename.ends_with(suffix) ? trialFor(filename.substr(0,filename.size()-suffix.size())) : 0u;
    if ((slot && xml.find("<MicroSequence>") != xml.npos) ||
        (filename == "GoToChinaBoss.seq.xml" && xml.find("SR_Usual_ChinaNightBoss") != xml.npos))
    {
        // The existing Super Sonic document supplies the timer, pause, retry and native
        // results dispatch. No night stage, Werehog scripts or story clear/autosave.
        constexpr std::string_view route =
            "<?xml version=\"1.0\" encoding=\"utf-8\"?><MicroSequence>"
            "<SequenceUnit><type>MicroSequence</type><param><FileName>SR_EnterEggManLandBoss</FileName></"
            "param></SequenceUnit>"
            "<SequenceUnit><type>RegisterClearFlag</type><param><FlagName /></param></SequenceUnit>"
            "<SequenceUnit><type>WaitStageEnd</type><param><WhenTerminate>GoToWorldMap</WhenTerminate>"
            "<WhenAbort>GoToWorldMap</WhenAbort></param></SequenceUnit>"
            "<SequenceUnit><type>MicroSequence</type><param><FileName>GoToWorldMap</FileName></param></"
            "SequenceUnit>"
            "</MicroSequence>";
        if (replace(bytes, size, route))
        {
            if (slot) trialSequences.fetch_or(slot);
            else sequenceReady = true;
        }
    }
}
inline bool available(const std::filesystem::path &root)
{
    if (!catalogReady || !sequenceReady)
        return false;
    std::ifstream file(root / "SoloGaia" / "Phoenix.bin", std::ios::binary);
    char magic[4]{};
    uint32_t size = 0;
    if (!file.read(magic, 4) || std::memcmp(magic, "PHX8", 4) != 0 ||
        !file.read(reinterpret_cast<char *>(&size), 4) || size == 0 || size > 11347)
        return false;
    std::string profile(size, 0);
    if (!file.read(profile.data(), size) || profile.find("<SceneEffect.prm.xml>") == profile.npos ||
        !profile.ends_with("</SceneEffect.prm.xml>"))
        return false;
    std::lock_guard lock(profileLock);
    sceneProfile = std::move(profile);
    return true;
}
} // namespace PhoenixRoute
