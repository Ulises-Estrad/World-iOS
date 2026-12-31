#include "arcade_music.h"
#include "restoration.h"
#include <cassert>

int main() {
    using namespace Story;
    using namespace Restoration;
    title();
    assert(requested.exchange(Movie::None) == Movie::Fleet);
    title();
    assert(requested == Movie::None);
    for (unsigned hz : {30, 60, 90, 120, 144}) {
        const double dt = 1.0/hz;
        SkipHold hold;
        for (unsigned i=0; i<hz*2; ++i) assert(!hold.update(true,dt));
        hold.update(false,dt);
        assert(!hold.update(true,2.5)); // A stalled frame cannot skip.
        for (unsigned i=0; i<hz/3; ++i) assert(!hold.update(true,dt));
        assert(hold.seconds>0 && !hold.update(false,dt) && hold.seconds==0);
        for (unsigned i=0; i<hz; ++i) assert(!hold.update(true,dt));
        assert(hold.update(true,dt));
    }
    // The new sequence has a separate movie document before Action.
    std::string xml = "<MicroSequence><!--" + std::string(230, 'a') +
        "--><SequenceUnit><type>ChangeStage</type><param><StageType>Action</StageType>"
        "<RankTable><S>150000</S></RankTable></param></SequenceUnit></MicroSequence>";
    assert(!prepare("GoToDarkGaia.seq.xml",xml.data(),xml.size()));
    assert(prepare("SR_EnterDarkGaia1st.seq.xml",xml.data(),xml.size()));
    assert(xml.find(">Plain<")<xml.find(">Action<") && xml.find("<S>150000")!=xml.npos);
    assert(!prepare("SR_EnterDarkGaia1st.seq.xml",xml.data(),xml.size()));
    select("GoToDarkGaia");
    loadingFinished(true);
    loadingFinished(true);
    assert(requested.exchange(Movie::None) == Movie::Colossus);
    stage("BossDarkGaia1_1Run",true,false);
    loadingFinished();
    assert(requested == Movie::None);
    stage("BossDarkGaia1_3Run",true,false);
    loadingFinished(true);
    assert(requested.exchange(Movie::None) == Movie::Perfect);
    stage("BossFinalDarkGaia",false,true);
    loadingFinished();
    assert(requested == Movie::None);
    stage("WorldMap",false,false);
    StageMusic music;
    assert(!music.defer(10, Movie::Fleet, false));
    assert(!music.defer(10, Movie::Colossus, false));
    assert(!music.defer(10, Movie::None, true));
    for (Movie film : {Movie::Colossus,Movie::Perfect}) {
        assert(music.defer(7, film, true));
        assert(!music.take(7, false));
        music.returned(Movie::Awakening);
        assert(!music.take(7, false));
        music.returned(film);
        assert(!music.take(7, true) && !music.take(9, false));
        assert(music.take(7, false) && !music.take(7, false));
        assert(music.defer(7, film, true));
        music.cancel(7);
        music.returned(film);
        assert(!music.take(7, false));
    }
    using ArcadeMusic::ObserveBossArchive;
    ObserveBossArchive("#BossFinalDarkGaia.arl");
    assert(requested == Movie::None);
    ArcadeMusic::BeginStage(ArcadeNative::FindStage("GoToDarkGaia"));
    loadingFinished(); // The outgoing world map must not release this cue.
    assert(requested == Movie::None);
    ObserveBossArchive("#BossDarkGaia1_1Run.ar.00");
    assert(requested == Movie::None);
    loadingFinished();
    assert(requested.exchange(Movie::None) == Movie::Colossus);
    loadingFinished();
    assert(requested == Movie::None);
    ObserveBossArchive("#BossDarkGaia1_2Run.arl");
    ObserveBossArchive("#BossDarkGaia1_3Run.arl");
    ObserveBossArchive("BossFinalDarkGaia.arl"); // prefetch only
    assert(requested == Movie::None);
    ObserveBossArchive("#BossFinalDarkGaia.arl");
    assert(requested == Movie::None);
    loadingFinished();
    assert(requested.exchange(Movie::None) == Movie::Perfect);
    loadingFinished();
    assert(requested == Movie::None);
    ObserveBossArchive("#BossFinalDarkGaia.ar.00");
    loadingStarted(); // a second request before the card drew
    assert(!hideGaiaTitle() && !hideGaiaTitle());
    for (int retry=0;retry<3;retry++) {
        loadingStarted();
        ObserveBossArchive("#BossFinalDarkGaia.arl");
        loadingFinished();
        assert(hideGaiaTitle() && requested==Movie::None);
    }
    ObserveBossArchive("#WorldMap.arl");
    assert(!hideGaiaTitle());
    ArcadeMusic::BeginStage(ArcadeNative::FindStage("GoToDarkGaia"));
    assert(!hideGaiaTitle());
    ObserveBossArchive("#BossDarkGaia1_1Run.arl");
    ObserveBossArchive("#WorldMap.arl");
    ObserveBossArchive("#BossFinalDarkGaia.arl");
    loadingFinished();
    assert(requested == Movie::None);
    struct Grades { unsigned SRank, ARank, BRank, CRank, DRank; };
    for (unsigned original : {120000,140000,155000}) {
        Grades t{original,0,0,0,0};
        act5Ranks(t);
        act5Ranks(t);
        assert(t.SRank==140000 && t.ARank==120000 && t.BRank==100000 &&
               t.CRank==80000 && t.DRank==60000);
    }
    ObserveBossArchive("#ActD_MykonosAct5.arl");
    assert(ArcadeMusic::act5Active);
    ObserveBossArchive("#ActD_MykonosAct2.arl");
    assert(!ArcadeMusic::act5Active);
    // Leave each of the 59 selector rows unfinished in turn. Finishing a
    // different territory or replaying any other clear cannot fill the gap.
    constexpr std::array expectedPieces{0u,2u,1u,0u,3u,4u,5u,4u,6u};
    static_assert(ArcadeNative::stages.size()==59);
    for (const auto& last : ArcadeNative::stages) {
        Checklist before, after;
        for (const auto& stage : ArcadeNative::stages) {
            before.include(stage.country,stage.sequence!=last.sequence);
            after.include(stage.country,true);
        }
        Progress p;
        p.read(before.complete());
        const unsigned missing=1u<<expectedPieces[last.country];
        assert(p.home==(all & ~missing) && p.moving==0);
        p.read(before.complete());
        assert(p.moving==0);
        p.read(after.complete());
        assert(p.home==all && p.moving==missing);
        p.read(after.complete());
        assert(p.moving==0);
    }
    static_assert(completePieces(1)==0 && completePieces(9)==1);
    static_assert(completePieces(1<<5)==0 && completePieces((1<<5)|(1<<7))==16);
    static_assert(completePieces(255)==63 && completePieces(511)==all);
    static_assert(joinedPrefix(0b10111)==7 && joinedPrefix(64)==0);
    for (unsigned prior=0; prior<512; ++prior) {
        Progress p;
        p.read(prior);
        assert(p.home==completePieces(prior) && p.moving==0);
        p.read(511);
        assert(p.moving==(all & ~completePieces(prior)));
        p.read(511);
        assert(!p.moving && p.home==all);
    }
}
