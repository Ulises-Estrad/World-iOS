#pragma once

#include "super_records.h"
#include <atomic>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

namespace DragoonRoute
{
inline constexpr std::string_view sequence = "GoToEggManLandBoss";
inline std::atomic_bool selected{false}, routeLoaded{false};
inline std::atomic_bool arenaRegistered{false}, arenaSequence{false};

// Do not launch with an older data pack that lacks the standalone stage.
inline bool arenaAvailable(const std::filesystem::path &root)
{
    if (!arenaRegistered || !arenaSequence) return false;
    for (auto name : {"#BossEggDragoon.ar.00", "#BossEggDragoon.arl",
                      "BossEggDragoon.ar.00", "BossEggDragoon.arl"})
    {
        std::error_code ec;
        if (std::filesystem::file_size(root / "game" / name, ec) < 16 || ec) return false;
    }
    return true;
}
// Count only the current attempt, from control to the last jab. Share
// the exact 60 Hz tick with the guest's time row and score conversion.
// The native clock can advance between the host reset and the HUD draw.
inline std::atomic_bool intro{false};
inline std::atomic_int clearTicks{-1};
inline constexpr auto rankLimits=SuperRecords::limits;
inline constexpr unsigned score(int ticks) { return SuperRecords::points(ticks); }
inline unsigned resultPoints(unsigned nativePoints)
{
    const int ticks=clearTicks.load();
    return selected && ticks>=0 ? score(ticks) : nativePoints;
}

// The Results project numbers its six rows from Time through Total.
// Match entire row subtrees so labels, digits, frames and glints vanish
// together, including in the extended layout with nested positions.
inline bool unusedResultRow(std::string_view path)
{
    constexpr std::string_view standard="ui_result/main/result_num_";
    constexpr std::string_view extended="ui_result_ex/main/number/result_num_1/position_";
    if (path.starts_with(standard)) path.remove_prefix(standard.size());
    else if (path.starts_with(extended)) path.remove_prefix(extended.size());
    else return false;
    return !path.empty() && path.front()>='2' && path.front()<='5' &&
           (path.size()==1 || path[1]=='/');
}

// Change only the two matching records of the in-memory application archive.
// The retail daytime row already owns the translated label and its picture.
// The native Super Sonic document provides pause, elapsed time and Results,
// without recording a Dark Gaia story clear or entering the Werehog route.
inline void prepare(std::string_view name, char *data, size_t size)
{
    std::string_view xml(data, size);
    if (name == "OtherArchiveTree.xml")
    {
        // Use the retail Dragoon slot for the standalone Super Sonic missions.
        // Only the player and common action resources belong to this stage.
        constexpr std::string_view node =
            "<Node><Tag><Key>Player</Key><Value>SuperSonic</Value></Tag>"
            "<Tag><Key>Type</Key><Value>Act</Value></Tag><UsageDefault>Stage</UsageDefault>"
            "<Archive>BossEggDragoon</Archive><Append>SuperSonic</Append>"
            "<Append>SonicActionCommonGeneral</Append></Node>";
        const auto at = xml.find("<Node>");
        if (at == xml.npos || xml.find("<Archive>BossEggDragoon</Archive>") != xml.npos) return;
        std::string tree(xml);
        tree.insert(at,node);
        std::erase(tree,'\t');
        std::erase(tree,'\r');
        std::erase(tree,'\n');
        if (tree.size() > size) return;
        std::memcpy(data,tree.data(),tree.size());
        std::memset(data+tree.size(),' ',size-tree.size());
        arenaRegistered = true;
        return;
    }
    if (name == "SR_EnterEggManLandBoss.seq.xml" && xml.find("<ArchiveName>BossEggDragoon</ArchiveName>") != xml.npos)
    {
        constexpr std::string_view stage =
            R"(<?xml version="1.0" encoding="utf-8"?><MicroSequence>)"
            "<SequenceUnit><type>SetFlag</type><param><FlagName>iFlag_LoadingDisplayType</FlagName>"
            "<FlagValue>3</FlagValue></param></SequenceUnit>"
            "<SequenceUnit><type>ChangeStage</type><param><StageType>Action</StageType>"
            "<CountryName>EggManLand</CountryName><ArchiveName>BossEggDragoon</ArchiveName>"
            "<SettingName>Stage</SettingName><IsEvil>false</IsEvil><LoadingResourceID>L3</LoadingResourceID>"
            "<RankTable><S>100000</S><A>90000</A><B>80000</B><C>70000</C><D>60000</D><E>0</E></RankTable>"
            "<BaseTime>1300</BaseTime></param></SequenceUnit>"
            "<SequenceUnit><type>SetPresence</type><param><Area>EggManLand</Area><State>Boss</State>"
            "</param></SequenceUnit></MicroSequence>";
        if (stage.size() > size) return;
        std::memcpy(data,stage.data(),stage.size());
        std::memset(data+stage.size(),' ',size-stage.size());
        arenaSequence = true;
        return;
    }
    if (name == "StageList.xml")
    {
        const auto start = xml.find("<boss_eggmanland>");
        const auto end = xml.find("</main>", start);
        if (start == xml.npos || end == xml.npos) return;
        const auto row = xml.substr(start, end-start);
        if (row.find("<SeqId>GoToEggManLandBoss</SeqId>") == row.npos) return;
        const auto gate = row.find("<EnableFlag flag=\"bFlag_Event_M8_16\"");
        const auto stop = row.find("/>", gate);
        if (gate != row.npos && stop != row.npos)
            std::memset(data + start + gate, ' ', stop + 2 - gate);
    }
    if (name != "SR_Usual_EggManLandBoss.seq.xml") return;
    constexpr std::string_view launch =
        "<?xml version=\"1.0\" encoding=\"utf-8\"?><MicroSequence>"
        "<SequenceUnit><type>MicroSequence</type><param><FileName>SR_EnterEggManLandBoss</FileName></param></SequenceUnit>"
        "<SequenceUnit><type>RegisterClearFlag</type><param><FlagName/></param></SequenceUnit>"
        "<SequenceUnit><type>WaitStageEnd</type><param><WhenTerminate>GoToWorldMap</WhenTerminate>"
        "<WhenAbort>GoToWorldMap</WhenAbort></param></SequenceUnit>"
        "<SequenceUnit><type>MicroSequence</type><param><FileName>GoToWorldMap</FileName></param></SequenceUnit>"
        "</MicroSequence>";
    if (size < launch.size() || xml.find("SR_EnterEggManLandBoss") == xml.npos) return;
    std::memcpy(data, launch.data(), launch.size());
    std::memset(data+launch.size(), ' ', size-launch.size());
    routeLoaded = true;
}

inline bool available(const std::filesystem::path &root)
{
    if (!routeLoaded) return false;
    const auto folder=root / "SoloGaia/Dragoon";
    auto version=[&](const char *name, unsigned expected) {
        std::ifstream file(folder/name, std::ios::binary);
        unsigned word=0;
        return file.read(reinterpret_cast<char*>(&word),sizeof(word)) && word==expected;
    };
    // A placeholder bank would leave the native music director silent.
    std::ifstream music(folder/"bgm_boss_last2.csb", std::ios::binary);
    char signature[4];
    return version("Scene.bin",110) && version("Audio.bin",48000) &&
           music.read(signature,sizeof(signature)) && std::memcmp(signature,"@UTF",4)==0;
}
}
