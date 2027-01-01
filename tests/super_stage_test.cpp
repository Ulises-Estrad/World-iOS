#include "arcade_music.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>

using namespace SuperStage;

static std::string patch(std::string filename, std::string sample,
                         const std::filesystem::path& source, const std::filesystem::path& output)
{
    if (!source.empty())
    {
        std::ifstream input(source / filename, std::ios::binary);
        assert(input);
        sample.assign(std::istreambuf_iterator<char>(input), {});
    }
    const auto originalSize = sample.size();
    PhoenixRoute::prepare(filename, sample.data(), sample.size());
    const auto once = sample;
    PhoenixRoute::prepare(filename, sample.data(), sample.size());
    assert(once == sample && sample.size() == originalSize);
    if (!output.empty()) std::ofstream(output / filename, std::ios::binary) << sample;
    return sample;
}

int main(int argc, char** argv)
{
    namespace fs = std::filesystem;
    const fs::path source = argc == 3 ? argv[1] : "";
    const fs::path output = argc == 3 ? argv[2] : "";
    const auto tree = patch("ArchiveTree.xml", "<ArchiveTree><Param><Value>BossEggDragoon</Value></Param>" + std::string(2000,'\t') +
        "<Include>OtherArchiveTree.xml</Include></ArchiveTree>", source, output);
    assert(archives && tree.find("<Include>OtherArchiveTree.xml</Include>") != tree.npos);
    std::set<std::string_view> unique;
    for (const auto& m : missions)
    {
        assert(forSequence(m.sequence) == &m && forArchive(m.archive) == &m);
        assert(tree.find("<Value>" + std::string(m.archive) + "</Value>") != tree.npos);
        assert(unique.insert(m.archive).second && unique.insert(m.entry).second);
        assert(tree.find(node(m.archive)) != tree.npos && !ready(m.sequence));
        const auto filename = std::string(m.entry) + ".seq.xml";
        const std::string sign = "<ArchiveName>" + std::string(m.original) + "</ArchiveName>";
        assert(patch(filename, sign, {}, {}) == sign && !ready(m.sequence));
        const std::string unrelated(1100,'x');
        assert(patch(filename, unrelated, {}, {}) == unrelated && !ready(m.sequence));
        const auto target = patch(filename, sign + std::string(1000,' '), source, output);
        assert(ready(m.sequence) && target.starts_with(stage(m.country, m.archive)));
        assert(target.find("BossEggDragoon") == target.npos && target.find("BossFinalDarkGaia") == target.npos);
        const auto start = patch(std::string(m.sequence) + ".seq.xml",
            "<MicroSequence>SR_Usual_ChinaNightBoss" + std::string(600,' '), source, output);
        assert(start.find(m.entry) != start.npos && start.find("SR_EnterEggManLandBoss") == start.npos);
        assert(start.find("WaitStageEnd") != start.npos && start.find("AutoSave") == start.npos);
        assert(start.find("WhenAbort>GoToWorldMap") != start.npos && start.find("WhenTerminate>GoToWorldMap") != start.npos);
        assert(node(m.archive).find("<Append>BossEggDragoon</Append>") != std::string::npos);
        using namespace ArcadeMusic;
        BeginStage(ArcadeNative::FindStage(m.sequence));
        assert(PhoenixRoute::selected && PhoenixRoute::trial == m.trial && !DragoonRoute::selected);
        // The empty pack is shared. It can be re-opened on a native retry.
        for (int i = 0; i < 2; ++i)
        {
            ObserveBossArchive("#BossEggDragoon.arl");
            ObserveBossArchive("BossEggDragoon.ar.00");
            assert(PhoenixRoute::selected && PhoenixRoute::trial == m.trial && !DragoonRoute::selected);
        }
        ObserveBossArchive("#WorldMap.arl");
        assert(!PhoenixRoute::selected && !DragoonRoute::selected);
        BeginStage(ArcadeNative::FindStage("GoToEggManLandBoss"));
        ObserveBossArchive("#" + std::string(m.archive) + ".arl");
        ObserveBossArchive(std::string(m.archive) + ".ar.00");
        assert(PhoenixRoute::selected && PhoenixRoute::trial == m.trial && !DragoonRoute::selected);
        assert(superGaia && soloGaia);
        ObserveBossArchive("#WorldMap.arl");
        assert(!PhoenixRoute::selected && !DragoonRoute::selected && !soloGaia);
    }
    assert(!forSequence("GoToEggManLandBoss") && !forArchive("BossEggDragoon"));
    assert(tree.find("<DefArchive>ActN_EggmanLand_Boss</DefArchive>") == tree.npos);
    std::cout << "Five unique Super Sonic stage calls and their shared player pack verified.\n";
}
