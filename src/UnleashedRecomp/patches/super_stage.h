#pragma once

#include <atomic>
#include <string>
#include <string_view>

namespace SuperStage
{
// A mission has its own native entry, archive key and country. The entry
// slots are the original night variants of these five Arcade selections.
struct Mission
{
    unsigned trial;
    std::string_view sequence, entry, country, archive, original;
    constexpr unsigned bit() const { return trial ? trial : 16u; }
};
inline constexpr Mission missions[] = {
    {1, "GoToMykonosETF", "SR_EnterMykonosNightETF", "Mykonos", "BossSuperTitan", "Town_MykonosETF_Night"},
    {2, "GoToSnowETF", "SR_EnterSnowNightETF", "Snow", "BossSuperMother", "Town_SnowETF_Night"},
    {4, "GoToNYETF", "SR_EnterNYNightETF", "NY", "BossSuperMaster", "Town_NYCityETF_Night"},
    {8, "GoToPetraBoss", "SR_EnterPetraNightBoss", "Petra", "BossSuperGuardian", "BossPetra"},
    {0, "GoToChinaBoss", "SR_EnterChinaNightBoss", "China", "BossSuperPhoenix", "BossPhoenix"},
};
inline constexpr const Mission* forSequence(std::string_view name)
{
    for (auto& mission : missions) if (name == mission.sequence) return &mission;
    return nullptr;
}
inline constexpr const Mission* forArchive(std::string_view name)
{
    if (name.starts_with("BossSuper"))
        for (auto& mission : missions) if (name == mission.archive) return &mission;
    return nullptr;
}
inline std::atomic_uint entries{0};
inline std::atomic_bool archives{false};
inline bool ready(std::string_view sequence)
{
    auto* m = forSequence(sequence);
    return m && archives.load() && (entries.load() & m->bit());
}

inline std::string stage(std::string_view country, std::string_view archive)
{
    std::string xml =
        R"(<?xml version="1.0" encoding="utf-8"?><MicroSequence>)"
        "<SequenceUnit><type>SetFlag</type><param><FlagName>iFlag_LoadingDisplayType</FlagName>"
        "<FlagValue>3</FlagValue></param></SequenceUnit>"
        "<SequenceUnit><type>ChangeStage</type><param><StageType>Action</StageType><CountryName>";
    xml.append(country).append("</CountryName><ArchiveName>").append(archive);
    xml += "</ArchiveName><SettingName>Stage</SettingName><IsEvil>false</IsEvil><LoadingResourceID>L3</LoadingResourceID>"
        "<RankTable><S>100000</S><A>90000</A><B>80000</B><C>70000</C><D>60000</D><E>0</E></RankTable>"
        "<BaseTime>1300</BaseTime></param></SequenceUnit>"
        "<SequenceUnit><type>SetPresence</type><param><Area>";
    xml.append(country).append("</Area><State>Boss</State></param></SequenceUnit></MicroSequence>");
    return xml;
}
inline std::string node(std::string_view archive)
{
    std::string xml =
        "<Node><Tag><Key>Player</Key><Value>SuperSonic</Value></Tag>"
        "<Tag><Key>Type</Key><Value>Act</Value></Tag><UsageDefault>Stage</UsageDefault><Archive>";
    xml.append(archive).append("</Archive>");
    // This pack contains Stage.stg.xml, light data, the player and HUD
    // assets. It has no boss model, director, cutscene or terrain.
    if (archive != "BossEggDragoon") xml += "<Append>BossEggDragoon</Append>";
    xml += "<Append>SuperSonic</Append><Append>SonicActionCommonGeneral</Append></Node>";
    return xml;
}
}
