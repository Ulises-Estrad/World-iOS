#include <api/SWA.h>
#include <cpu/guest_stack_var.h>
#include <kernel/function.h>
#include <os/logger.h>
#include <ui/options_menu.h>
#include <user/paths.h>
#include <ui/arcade_country_caption.h>
#include "arcade_selector.h"
#include "arcade_globe.h"
#include "restoration.h"
#include <app.h>
#include <array>
#include <bit>
#include "arcade_music.h"
#include "day_checkpoint.h"
#include "arcade_native_catalog.h"
#include <string_view>
#include <vector>
#include <algorithm>

PPC_FUNC_IMPL(__imp__sub_8258B558);
PPC_FUNC_IMPL(__imp__sub_8256E9F0);
PPC_FUNC_IMPL(__imp__sub_82570610);
PPC_FUNC_IMPL(__imp__sub_82573F88);
PPC_FUNC_IMPL(__imp__sub_8251F900);
PPC_FUNC_IMPL(__imp__sub_82589AE0);
PPC_FUNC_IMPL(__imp__sub_82589670);
PPC_FUNC_IMPL(__imp__sub_8258AA08);
PPC_FUNC_IMPL(__imp__sub_82588948);
PPC_FUNC_IMPL(__imp__sub_8256F1A8);
PPC_FUNC_IMPL(__imp__sub_82588E78);
PPC_FUNC_IMPL(__imp__sub_82B4E608);
PPC_FUNC_IMPL(__imp__sub_8256D338);
PPC_FUNC_IMPL(__imp__sub_82486258);
PPC_FUNC_IMPL(__imp__sub_82573798);

#if defined(UNLEASHED_RECOMP_DAY_STAGE_ARCADE)
namespace
{
    constexpr bool isCoolEdgeAct(std::string_view stage)
    {
        constexpr std::string_view prefix = "ActD_SubSnow_0";
        return stage == "ActD_Snow" ||
               (stage.size() == prefix.size() + 1 && stage.starts_with(prefix) &&
                stage.back() >= '1' && stage.back() <= '5');
    }

    static_assert(isCoolEdgeAct("ActD_Snow") && isCoolEdgeAct("ActD_SubSnow_01") &&
                  isCoolEdgeAct("ActD_SubSnow_02") && isCoolEdgeAct("ActD_SubSnow_03") &&
                  isCoolEdgeAct("ActD_SubSnow_04") && isCoolEdgeAct("ActD_SubSnow_05"));
    static_assert(!isCoolEdgeAct("Act_EggmanLand") && !isCoolEdgeAct("ActN_Snow") &&
                  !isCoolEdgeAct("ActD_SubSnow_01_extra") && !isCoolEdgeAct(""));
}

// Sonic's ground contact (8231B530) maps Havok property 0x2010 to flag 8.
// The OnIce transition and the 2D/3D movement updates both query it here.
// Leave the contact itself intact for collision, surface sounds and effects.
PPC_FUNC_IMPL(__imp__sub_82317EA0);
PPC_FUNC(sub_82317EA0)
{
    const bool iceQuery = ctx.r4.u32 == 8;
    __imp__sub_82317EA0(ctx, base);
    if (!iceQuery || !ctx.r3.u32) return;

    const auto* doc = SWA::CGameDocument::GetInstance();
    const char* stage = doc && doc->m_pMember ? doc->m_pMember->m_StageName.c_str() : nullptr;
    if (stage && isCoolEdgeAct(stage))
        ctx.r3.u64 = 0;
}
#endif

// sub_82B6FB28 binds the mission key before the retail read/compare/write
// functions run. Fix this one binding, leaving the two save rows independent.
PPC_FUNC_IMPL(__imp__sub_8251A5A0);
PPC_FUNC(sub_8251A5A0)
{
    ctx.r4.u32 = SuperRecords::missionKey(ctx.r4.u32, ArcadeMusic::act5Active.load());
    __imp__sub_8251A5A0(ctx, base);
}

// Normal Sonic's results use a different constructor from the Super fights.
// Keep the retail time row and ranking animation. Discard all score categories
// for these three routes before any of the result widgets consume them.
PPC_FUNC_IMPL(__imp__sub_8235C908);
PPC_FUNC(sub_8235C908)
{
    // The retail results constructor fetches m_ScoreInfo at +0x1D8,
    // then calls sub_8245F010 on the final score (including bonuses).
    if (ArcadeMusic::act5Active)
        if (auto doc = SWA::CGameDocument::GetInstance(); doc && doc->m_pMember)
            Story::act5Ranks(doc->m_pMember->m_ScoreInfo);
    const auto slot = ArcadeMusic::dayBossSlot.load();
    const uint32_t result = SuperRecords::dayBoss(slot) ? ctx.r4.u32 : 0;
    if (result)
    {
        auto* document = SWA::CGameDocument::GetInstance();
        if (document && document->m_pMember)
            GuestToHostFunction<void>(sub_8245FF80, &document->m_pMember->m_ScoreInfo);
    }
    __imp__sub_8235C908(ctx, base);
    if (!result) return;

    const float seconds = std::bit_cast<float>(uint32_t(PPC_LOAD_U32(result + 52)));
    if (!(seconds > 0 && seconds < 86400.f)) return;
    const int elapsed = std::max(1, int(double(seconds) * 100.0));
    for (uint32_t offset = 28; offset <= 48; offset += 4)
        PPC_STORE_U32(result + offset, 0);
    PPC_STORE_U32(result + 52, std::bit_cast<uint32_t>(SuperRecords::daySeconds(elapsed)));
    PPC_STORE_U32(result + 56, PPC_LOAD_U32(result + 24));
    PPC_STORE_U32(result + 60, SuperRecords::dayGrade(elapsed));
    bool improved = false;
    SuperRecords::record(GetSaveFilePath(true), slot, elapsed, &improved);
    // The retail sequence builds a second copy for the results scene.
    // A tie with its first copy must not clear this run's new-record flag.
    if (improved) ArcadeMusic::dayTimeImproved = true;
}

// CWorldMapSun owns the original word_map_sun particle effect. Normal globe
// navigation positions it through 82573958 (called at 82583678); direct stage
// selection can bypass that first update. Initialize its native daytime pose
// once. Leave the sun, planet pieces and exposed core to their native
// controllers. Only the camera orbits in response to country selection.
PPC_FUNC(sub_82573798)
{
    __imp__sub_82573798(ctx, base);
#if defined(UNLEASHED_RECOMP_DAY_STAGE_ARCADE)
    if (ctx.r3.u32)
    {
        const PPCContext saved = ctx;
        guest_stack_var<std::array<uint32_t, 4>> rotation;
        rotation.get()->fill(0); // four big-endian float zeros
        ctx.r4.u32 = g_memory.MapVirtual(rotation.get());
        sub_82573958(ctx, base);
        ctx = saved;
        LOGN("Arcade native: initialized original background sun without time input");
    }
#endif
}

#if defined(UNLEASHED_RECOMP_DAY_STAGE_ARCADE)
namespace
{
    std::atomic<ArcadeGlobe::Angles> orbitTarget{ArcadeGlobe::Angles{}};
    std::atomic<ArcadeGlobe::Angles> returnTarget{ArcadeGlobe::Angles{}};
    std::atomic<ArcadeGlobe::Angles> displayedOrbit{ArcadeGlobe::Angles{}};

    // Read the live marker list used by the native 82573F88 picker. The
    // drawing thread receives only an angle pair, never a guest pointer.
    ArcadeGlobe::Angles countryOrbit(uint8_t* base, uint32_t core, unsigned id)
    {
        if (!core) return {};
        const auto begin = PPC_LOAD_U32(core + 0x14), end = PPC_LOAD_U32(core + 0x18);
        if (!begin || end < begin || (end - begin) % 8 || end - begin > 64 * 8) return {};
        for (auto row = begin; row < end; row += 8)
        {
            const auto marker = PPC_LOAD_U32(row);
            if (!marker || PPC_LOAD_U32(marker + 0x24) != id) continue;
            auto coord = [&](unsigned offset) { return std::bit_cast<float>(uint32_t(PPC_LOAD_U32(marker + offset))); };
            return ArcadeGlobe::direction(coord(0x10), coord(0x14), coord(0x18));
        }
        // The retail marker list can omit countries locked in story mode.
        // Arcade still offers those rows. Use the original detached/joined
        // angles from 82576630 when the marker was not instantiated.
        if (id >= Restoration::pieceFor.size()) return {};
        const uint32_t globe = PPC_LOAD_U32(core + 48);
        if (!globe) return {};
        const uint32_t first = PPC_LOAD_U32(globe + 408);
        if (!first || PPC_LOAD_U32(globe + 412) - first != 7 * 24) return {};
        const bool joined = base[first + Restoration::pieceFor[id]*24 + 21] != 0;
        const uint32_t angles = (joined ? 0x820386C8u : 0x82038680u) + id*8;
        return {std::bit_cast<float>(uint32_t(PPC_LOAD_U32(angles))),
                std::bit_cast<float>(uint32_t(PPC_LOAD_U32(angles + 4)))};
    }

    // FCO labels have separate text boxes, outside the CSD panel transforms.
    // Only touch the live mission's typed boxes.
    uint32_t textBox(uint8_t* base, uint32_t slot)
    {
        const auto owner = PPC_LOAD_U32(slot);
        if (!owner || PPC_LOAD_U32(owner) != 0x820C5684) return 0;
        const auto text = PPC_LOAD_U32(owner + 4);
        return text && PPC_LOAD_U32(text) == 0x8211D880 ? text : 0;
    }

    void placeList(uint8_t* base, uint32_t list)
    {
        if (!list || PPC_LOAD_U32(list) != 0x820377E4) return;
        // 8256D5B8 starts a second marquee copy after one second.
        // All arcade names fit, so keep its delay timer at zero.
        PPC_STORE_U32(list + 0xC4, 0);
        for (unsigned i = 0; i < 8; ++i)
            if (const auto text = textBox(base, list + 0x80 + i * 8))
                PPC_STORE_U32(text + 0x38, std::bit_cast<uint32_t>(294.f + ArcadeCountryCaption::StageOffset));
    }

    void placeText(uint8_t* base, uint32_t mission)
    {
        placeList(base, PPC_LOAD_U32(mission + 0x38));
        if (const auto guide = textBox(base, mission + 0x48))
        {
            // The retail English line can run slightly past its advance
            // width. Centre its rendered extent between the panel borders.
            PPC_STORE_U32(guide + 0x38, std::bit_cast<uint32_t>(705.f + ArcadeCountryCaption::GuideOffset));
            PPC_STORE_U32(guide + 0x40, std::bit_cast<uint32_t>(276.f));
        }
    }

    void updateOrbit(uint8_t* base, uint32_t camera)
    {
        static thread_local ArcadeGlobe::Orbit orbit;
        static thread_local uint32_t active = 0;
        const auto target = orbitTarget.load(std::memory_order_relaxed);
        if (!target.valid() || active != camera)
        {
            orbit = {};
            active = target.valid() ? camera : 0;
            if (!active) return;
        }
        const auto clock = PPC_LOAD_U32(camera + 12);
        if (!clock) return;
        auto read = [&](uint32_t address) { return std::bit_cast<float>(uint32_t(PPC_LOAD_U32(address))); };
        // Same delta as the native joystick path (82E627D0). Preserve the
        // original view distance, entry/exit animation and matrix update.
        const auto next = orbit.advance({read(camera + 0xD0), read(camera + 0xD4)}, target, read(clock + 36));
        displayedOrbit.store(next, std::memory_order_relaxed);
        PPC_STORE_U32(camera + 0xD0, std::bit_cast<uint32_t>(next.pitch));
        PPC_STORE_U32(camera + 0xD4, std::bit_cast<uint32_t>(next.yaw));
    }
}
#endif

// CWorldMapCamera reads the separate raw pad (83361F5C), outside the stage
// list's cached-input scope. Its +E8 flag skips only joystick rotation
// (824862BC..82486350), preserving camera transitions, flags and starfield.
PPC_FUNC(sub_82486258)
{
#if defined(UNLEASHED_RECOMP_DAY_STAGE_ARCADE)
    const uint32_t camera = ctx.r3.u32;
    const uint8_t saved = base[camera + 0xE8];
    base[camera + 0xE8] = 1;
    updateOrbit(base, camera);
    __imp__sub_82486258(ctx, base);
    base[camera + 0xE8] = saved;
#else
    __imp__sub_82486258(ctx, base);
#endif
}

// During map setup the native fly-in writes its own free-camera angles.
// Keep the fixed branch (+234) in control until the stage list is ready.
PPC_FUNC_IMPL(__imp__sub_82486188);
PPC_FUNC(sub_82486188)
{
    static thread_local ArcadeGlobe::ReturnOrbit path;
    const auto camera = ctx.r3.u32;
    const auto target = orbitTarget.load(std::memory_order_relaxed);
    const auto returning = returnTarget.load(std::memory_order_relaxed);
    auto read = [&](uint32_t address) { return std::bit_cast<float>(uint32_t(PPC_LOAD_U32(address))); };
    const ArcadeGlobe::Eye eye{read(camera + 240), read(camera + 244), read(camera + 248)};
    if (target.valid()) {
        // Hand off the actual final view. The usual country spring handles
        // any remaining motion, including an immediate bumper press.
        const auto view = eye.angles();
        const auto seed = view.valid() ? view : target;
        PPC_STORE_U32(camera + 208, std::bit_cast<uint32_t>(seed.pitch));
        PPC_STORE_U32(camera + 212, std::bit_cast<uint32_t>(seed.yaw));
        base[camera + 234] = 0;
        path = {};
        sub_82486258(ctx,base);
        return;
    }
    if (!returning.valid()) path = {};
    else if (const auto clock = PPC_LOAD_U32(camera + 12)) {
        const auto next = path.advance(eye, returning, read(camera + 216), read(clock + 36));
        PPC_STORE_U32(camera + 240, std::bit_cast<uint32_t>(next.x));
        PPC_STORE_U32(camera + 244, std::bit_cast<uint32_t>(next.y));
        PPC_STORE_U32(camera + 248, std::bit_cast<uint32_t>(next.z));
    }
    __imp__sub_82486188(ctx,base);
}

PPC_FUNC(sub_8256F1A8)
{
#if defined(UNLEASHED_RECOMP_DAY_STAGE_ARCADE)
    // The retail refresh appends integer metadata without clearing it. It was
    // only expected to run once per open; country switching reuses this widget.
    const auto list = ctx.r3.u32;
    PPC_STORE_U32(list + 0xF4, PPC_LOAD_U32(list + 0xF0));
#endif
    __imp__sub_8256F1A8(ctx, base);
#if defined(UNLEASHED_RECOMP_DAY_STAGE_ARCADE)
    // Open() writes retail coordinates for each new country. Move them
    // before the game caches its first frame of glyphs for the new list.
    placeList(base, list);
#endif
}

namespace { void enterWorld(uint8_t* base, uint32_t owner); }

PPC_FUNC(sub_8258AA08)
{
#if defined(UNLEASHED_RECOMP_DAY_STAGE_ARCADE)
    orbitTarget.store({}, std::memory_order_relaxed);
    returnTarget.store({}, std::memory_order_relaxed);
    ArcadeCountryCaption::SetVisible(false);
    enterWorld(base,ctx.r3.u32);
#endif
    __imp__sub_8258AA08(ctx, base);
}

PPC_FUNC(sub_82588948)
{
#if defined(UNLEASHED_RECOMP_DAY_STAGE_ARCADE)
    orbitTarget.store({}, std::memory_order_relaxed);
    returnTarget.store({}, std::memory_order_relaxed);
    ArcadeCountryCaption::SetVisible(false);
#endif
    __imp__sub_82588948(ctx, base);
}

namespace
{
    unsigned countryIndex = 0;
    bool insideWorldMap = false;
    uint32_t currentCore = 0;
    bool isolateWorldMapInput = false;
    bool insideNativeStageList = false;
    uint32_t pendingListPress = 0;
    struct CachedInputSnapshot { uint32_t address; std::array<uint8_t, 0x30> bytes; };
    std::vector<CachedInputSnapshot> cachedInputs;
    SWA::SPadState nativeListPad{};

    const char* GuestString(uint8_t* base, uint32_t field)
    {
        const uint32_t address = PPC_LOAD_U32(field);
        return address ? reinterpret_cast<const char*>(base + address) : nullptr;
    }

    bool installed(const ArcadeNative::Stage& stage);

    // Retail list vector at +0x100: 0x3C-byte rows, display string at +0,
    // launch sequence at +4. Confirmed by 82570818/40/68 and 8256DC98.
    void ApplyCatalog(PPCContext& ctx, uint8_t* base, uint32_t owner, unsigned country)
    {
        const uint32_t begin = PPC_LOAD_U32(owner + 0x104);
        const uint32_t end = PPC_LOAD_U32(owner + 0x108);
        if (!begin || end < begin || (end - begin) % 0x3C || end - begin > 256 * 0x3C)
        {
            LOGFN("Arcade native: invalid list for country {}", country);
            return;
        }
        uint32_t kept = 0;
        for (const auto& stage : ArcadeNative::stages)
        {
            if (stage.country != country)
                continue;
            if (!installed(stage)) continue;
            uint32_t found = end;
            for (uint32_t entry = begin + kept * 0x3C; entry < end; entry += 0x3C)
            {
                const char* sequence = GuestString(base, entry + 4);
                if (sequence && stage.sequence == sequence) { found = entry; break; }
            }
            if (found == end)
            {
                LOGFN("Arcade native: missing sequence {}", stage.sequence);
                continue;
            }
            const uint32_t target = begin + kept++ * 0x3C;
            if (found != target)
            {
                std::array<uint8_t, 0x3C> temporary;
                memcpy(temporary.data(), base + target, temporary.size());
                memcpy(base + target, base + found, temporary.size());
                memcpy(base + found, temporary.data(), temporary.size());
            }
            // Bosses already have their own localized names in the retail list.
            // The right-hand panel consumes the score, seconds and rank
            // directly from the selected 0x3c row in sub_82570EC0.
            auto slot = SuperRecords::slot(stage.sequence);
            if (stage.sequence == "GoToDarkGaia")
            {
                const auto best = SuperRecords::gaiaRecord(GetSaveFilePath(true));
                PPC_STORE_U32(target + 20, best.score);
                PPC_STORE_U32(target + 24, std::bit_cast<uint32_t>(best.seconds));
                PPC_STORE_U32(target + 28, best.rank);
            }
            else if (slot != SuperRecords::Slot::None)
            {
                const auto best = SuperRecords::read(GetSaveFilePath(true),slot);
                PPC_STORE_U32(target + 20, 0);
                PPC_STORE_U32(target + 24, std::bit_cast<uint32_t>(best.time(slot)));
                PPC_STORE_U32(target + 28, best.rank(slot));
            }
            else if (!SuperRecords::validClear(
                         std::bit_cast<float>(uint32_t(PPC_LOAD_U32(target + 24))), PPC_LOAD_U32(target + 28)))
            {
                // Reset the display row only. Rank six leaves the badge blank.
                PPC_STORE_U32(target + 20, 0);
                PPC_STORE_U32(target + 24, 0);
                PPC_STORE_U32(target + 28, 6);
            }
            if (!stage.labelKey)
                continue;
            const PPCContext saved = ctx;
            {
                const std::string resourceKey = *stage.labelKey
                    ? stage.labelKey : "Arcade_" + std::string(stage.sequence);
                guest_stack_var<Hedgehog::Base::CSharedString> label(resourceKey.c_str());
                ctx.r3.u32 = target;
                ctx.r4.u32 = g_memory.MapVirtual(label.get());
                sub_82DFB8F0(ctx, base);
            }
            ctx = saved;
        }
        if (kept == 0)
        {
            LOGFN("Arcade native: no catalog matches for country {}; retaining daytime list for diagnosis", country);
            return;
        }
        // Native vector erase releases rejected bosses/missions properly.
        if (begin + kept * 0x3C != end)
        {
            const PPCContext saved = ctx;
            {
                guest_stack_var<uint32_t> iterator;
                ctx.r3.u32 = g_memory.MapVirtual(iterator.get());
                ctx.r4.u32 = owner + 0x100;
                ctx.r5.u32 = begin + kept * 0x3C;
                ctx.r6.u32 = end;
                sub_8256DC98(ctx, base);
            }
            ctx = saved;
        }
        PPC_STORE_U32(owner + 0x1C, 0);
        PPC_STORE_U32(owner + 0x20, 0);
        PPC_STORE_U32(owner + 0x30, kept);
        // Open() rebuilds the backing vector but does not refresh an already
        // visible list. Clear every text box (including the selected marquee),
        // then run the native display/cache builder against the filtered rows.
        // Otherwise the old country's seven labels and launch cache survive.
        const PPCContext saved = ctx;
        for (unsigned slot = 0; slot < 8; ++slot)
        {
            const uint32_t text = PPC_LOAD_U32(owner + (slot < 7 ? 0x80 + slot * 8 : 0xB8));
            if (text) { ctx.r3.u32 = text; sub_82B51758(ctx, base); }
        }
        ctx.r3.u32 = owner;
        sub_8256F1A8(ctx, base);
        ctx = saved;
        LOGFN("Arcade native: country {} contains {} day acts", country, kept);
    }
}

namespace {
Restoration::Progress progress;
struct RestoreEvent {
    uint32_t owner=0;
    uint32_t context=0;
    uint32_t core=0;
    unsigned piece=0;
    bool started=false;
};
RestoreEvent restoration;

bool installed(const ArcadeNative::Stage& stage) {
    const auto trial = PhoenixRoute::trialFor(stage.sequence);
    if ((trial || stage.sequence == PhoenixRoute::sequence || stage.sequence == DragoonRoute::sequence) &&
        !DragoonRoute::arenaAvailable(GetGamePath())) return false;
    if (trial && (!(trial & PhoenixRoute::trialCatalog & PhoenixRoute::trialSequences) ||
                  !PhoenixRoute::trialsInstalled(GetGamePath(), trial))) return false;
    if (trial || stage.sequence == PhoenixRoute::sequence)
        return SuperStage::ready(stage.sequence) && PhoenixRoute::available(GetGamePath());
    if (stage.sequence == DragoonRoute::sequence) return DragoonRoute::available(GetGamePath());
    return true;
}

void readWorldProgress(uint8_t* base, uint32_t table, uint32_t save) {
    if (!table || !save) return;
    std::array<bool, ArcadeNative::stages.size()> cleared{};
    // The same daytime vectors and getters used by sub_8256E9F0. Look
    // through all countries without opening their UI or editing a save.
    for (unsigned country=0;country<9;country++) {
        auto visit=[&](uint32_t vec, auto fn) {
            auto first=PPC_LOAD_U32(vec+8),end=PPC_LOAD_U32(vec+12);
            if (!first || end<first || end-first>256*8 || (end-first)%8) return;
            for (auto row=first;row<end;row+=8) {
                uint32_t object=PPC_LOAD_U32(row);
                if (object) fn(object);
            }
        };
        visit(table+country*32,[&](uint32_t group) {
            visit(group,[&](uint32_t mission) {
                const auto* sequence=GuestString(base,mission);
                if (!sequence) return;
                const auto* stage=ArcadeNative::FindStage(sequence);
                if (!stage || stage->country!=country) return;
                const uint32_t key=PPC_LOAD_U32(mission+12);
                // Same gate as the native selector (8256EC74..8256ECA4).
                // Objective missions can have a time without a cleared goal.
                const bool objective=int32_t(PPC_LOAD_U32(mission+48))>=0;
                if (objective && !GuestToHostFunction<uint32_t>(sub_8251BF00,save,key))
                    return;
                const float time=GuestToHostFunction<float>(sub_8251B748,save,key);
                const unsigned rank=GuestToHostFunction<unsigned>(sub_8251B7A8,save,key);
                // Retail stores several mission IDs for a single selectable
                // act. An unused variant must not erase an earlier clear.
                if (SuperRecords::validClear(time,rank))
                    cleared[stage-ArcadeNative::stages.data()]=true;
            });
        });
    }
    const auto profile=GetSaveFilePath(true);
    Restoration::Checklist checklist;
    for (auto& stage: ArcadeNative::stages) {
        if (!installed(stage)) continue;
        bool complete=cleared[&stage-ArcadeNative::stages.data()];
        const auto slot=SuperRecords::slot(stage.sequence);
        if (slot!=SuperRecords::Slot::None) {
            const auto best=SuperRecords::read(profile,slot);
            complete=SuperRecords::validClear(best.time(slot),best.rank(slot));
        } else if (stage.sequence=="GoToDarkGaia") {
            const auto best=SuperRecords::gaiaRecord(profile);
            complete=SuperRecords::validClear(best.seconds,best.rank);
        }
        checklist.include(stage.country,complete);
    }
    progress.read(checklist.complete());
}

void enterWorld(uint8_t* base,uint32_t owner) {
    restoration={};
    const auto context=GuestToHostFunction<uint32_t>(sub_8315CF68,owner);
    const uint32_t core=context ? PPC_LOAD_U32(context+376) : 0;
    const auto* app=SWA::CApplicationDocument::GetInstance();
    if (!core || !base[context+332] || !app || !app->m_pMember) return;
    // These are the same two retained pointers used by the daytime list
    // (sub_824EE1F8 and sub_824EE0F8). The event precedes list creation.
    const auto member=g_memory.MapVirtual(app->m_pMember.operator->());
    readWorldProgress(base,PPC_LOAD_U32(member+356),PPC_LOAD_U32(member+312));
    if (!progress.moving) return;
    const auto piece=unsigned(std::countr_zero(progress.moving));
    LOGFN("Arcade map: restoring piece {}",piece+1);
    // The retail entry path in 8258AA08 binds bgm_planet_restored, the
    // piece camera and world_map_connection01..07 and enters state 4.
    restoration={owner,context,core,piece};
    PPC_STORE_U32(core+132,piece);
}
}

PPC_FUNC_IMPL(__imp__sub_82572F00);
PPC_FUNC(sub_82572F00) {
    const auto owner=ctx.r3.u32;
    const auto first=PPC_LOAD_U32(owner+408);
    const auto end=PPC_LOAD_U32(owner+412);
    if (first && end-first==7*24) {
        const auto prefix=Restoration::joinedPrefix(progress.home & ~progress.moving);
        for (unsigned i=0;i<7;i++) {
            const auto row=first+24*i;
            const unsigned bit=1u<<i;
            const bool done=(progress.home & bit)!=0;
            const bool moving=(progress.moving & bit)!=0;
            float distance=std::bit_cast<float>(uint32_t(PPC_LOAD_U32(row+16)));
            // The native renderer swaps in wmap_unionNN below .0001.
            // Leave a separately completed piece just above that threshold.
            const float resting=(prefix & bit)?0.f:.00011f;
            if (!done) distance=.10f;
            else if (!moving) distance=resting;
            else if (restoration.owner && restoration.piece==i) {
                if (!restoration.started) {
                    distance=.10f;
                    restoration.started=true;
                }
                // Run the retail motion with its own delta. Intercept only
                // the last step so out-of-order clears cannot join a gap.
                if (distance<=.00011f+float(ctx.f1.f64)*.025f) {
                    progress.moving &= ~bit;
                    distance=.00011f;
                }
            }
            PPC_STORE_U32(row+16,std::bit_cast<uint32_t>(distance));
            base[row+20]=(progress.moving & bit)!=0 && restoration.piece==i;
            base[row+21]=done && !moving;
        }
    }
    __imp__sub_82572F00(ctx,base);
}
PPC_FUNC(sub_82588E78)
{
#if defined(UNLEASHED_RECOMP_DAY_STAGE_ARCADE)
    // The native confirmation copies the selected row's launch sequence to
    // the world-map owner at +0xA8 before entering this transition.
    const auto* sequence = GuestString(base, ctx.r3.u32 + 0xA8);
    const auto* stage = sequence ? ArcadeNative::FindStage(sequence) : nullptr;
    const bool alternate = ArcadeMusic::BeginStage(stage);
    DayCheckpoint::begin(stage && !ArcadeMusic::soloGaia.load(std::memory_order_relaxed),
                         stage && stage->sequence == "GoToEggManLandAction");
    if (stage)
        LOGFN("Arcade music: {} uses {}", stage->sequence,
              PhoenixRoute::selected ? "Dark Gaia Phoenix" : DragoonRoute::selected ? "Egg Dragoon" : alternate ? "CrossWorlds" : "original");
    orbitTarget.store({}, std::memory_order_relaxed);
    returnTarget.store({}, std::memory_order_relaxed);
    ArcadeCountryCaption::SetVisible(false);
#endif
    __imp__sub_82588E78(ctx, base);
}

PPC_FUNC(sub_8256D338)
{
    const uint32_t owner = ctx.r3.u32;
    __imp__sub_8256D338(ctx, base);
#if defined(UNLEASHED_RECOMP_DAY_STAGE_ARCADE)
    const uint32_t begin = PPC_LOAD_U32(owner + 0x104);
    const uint32_t end = PPC_LOAD_U32(owner + 0x108);
    const uint64_t selected = uint64_t(PPC_LOAD_U32(owner + 0x1C)) + PPC_LOAD_U32(owner + 0x20);
    const uint32_t text = PPC_LOAD_U32(owner + 0xB8);
    if (!begin || end < begin || selected >= (end - begin) / 0x3C) return;
    const uint32_t row = begin + uint32_t(selected) * 0x3C;
    const char* key = GuestString(base, row);
    const char* sequence = GuestString(base, row + 4);
    // Read the same selected entry as the game's info panel, including
    // the list's scroll offset. A zero numeric score would still show digits.
    ArcadeCountryCaption::timeOnly = sequence &&
        (SuperRecords::slot(sequence) != SuperRecords::Slot::None || std::string_view(sequence) == "GoToDarkGaia");
    if (!text || !key || (!std::string_view(key).starts_with("Arcade_") &&
                 !(sequence && PhoenixRoute::trialFor(sequence)))) return;
    const PPCContext saved = ctx;
    // 824CD6F8 consumes both string arguments. Clone into raw guest slots,
    // leaving the row's shared string and our RAII cell string owned normally.
    guest_stack_var<std::array<uint32_t, 2>> consumed;
    guest_stack_var<Hedgehog::Base::CSharedString> cell("NameTag");
    const auto strings = g_memory.MapVirtual(consumed.get());
    ctx.r3.u32 = strings; ctx.r4.u32 = row;
    sub_82DFB920(ctx, base);
    ctx.r3.u32 = strings + 4; ctx.r4.u32 = g_memory.MapVirtual(cell.get());
    sub_82DFB920(ctx, base);
    ctx.r3.u32 = text; ctx.r4.u32 = strings; ctx.r5.u32 = strings + 4;
    sub_824CD6F8(ctx, base);
    ctx = saved;
#endif
}

// Retail menu input is a second, cached ring buffer, not SWA::SPadState.
// Its five button masks precede the axes (8256D634 repeat / 82571540 tapped).
PPC_FUNC(sub_82B4E608)
{
    __imp__sub_82B4E608(ctx, base);
#if defined(UNLEASHED_RECOMP_DAY_STAGE_ARCADE)
    if (!insideWorldMap || !ctx.r3.u32) return;
    static bool logged = false;
    if (!logged) { logged = true; LOGN("Arcade native: cached menu input isolated; Back and Pass Time disabled"); }
    const uint32_t address = ctx.r3.u32;
    auto entry = std::find_if(cachedInputs.begin(), cachedInputs.end(),
        [address](const auto& value) { return value.address == address; });
    if (entry == cachedInputs.end())
    {
        CachedInputSnapshot snapshot{address, {}};
        memcpy(snapshot.bytes.data(), base + address, snapshot.bytes.size());
        cachedInputs.push_back(snapshot);
        entry = cachedInputs.end() - 1;
    }
    memcpy(base + address, entry->bytes.data(), entry->bytes.size());
    if (isolateWorldMapInput && (!insideNativeStageList || OptionsMenu::s_isVisible))
        memset(base + address, 0, entry->bytes.size());
    else
    {
        if (insideNativeStageList && pendingListPress)
        {
            // 8256D634 checks the previous scroll delay before reading
            // the repeat pulse. Clear it once for a new vertical press.
            // The cached menu pad includes both D-pad and stick edges.
            constexpr uint32_t up = SWA::eKeyState_DpadUp | SWA::eKeyState_LeftStickUp;
            constexpr uint32_t down = SWA::eKeyState_DpadDown | SWA::eKeyState_LeftStickDown;
            const uint32_t held = PPC_LOAD_U32(address);
            const uint32_t fresh = PPC_LOAD_U32(address + 8) & held & (up | down);
            if (fresh && bool(held & up) != bool(held & down))
            {
                PPC_STORE_U32(pendingListPress + 0xFC, 0);
                pendingListPress = 0;
            }
        }
        for (unsigned offset = 0; offset < 0x14; offset += 4)
            PPC_STORE_U32(address + offset, PPC_LOAD_U32(address + offset) & ~(isolateWorldMapInput ? 0xAu : 0x8u));
    }
#endif
}

PPC_FUNC(sub_8251F900)
{
#if defined(UNLEASHED_RECOMP_DAY_STAGE_ARCADE)
    if (const auto* sequence = GuestString(base, ctx.r3.u32); sequence && ArcadeNative::FindStage(sequence))
    {
        ctx.r3.u64 = 1;
        return;
    }
#endif
    __imp__sub_8251F900(ctx, base);
}

PPC_FUNC(sub_82570610)
{
#if defined(UNLEASHED_RECOMP_DAY_STAGE_ARCADE)
    ctx.r5.u32 = 1; // Native CWorldMapMission::Open(country, daytime).
#endif
    __imp__sub_82570610(ctx, base);
}

PPC_FUNC(sub_8256E9F0)
{
    const uint32_t owner = ctx.r3.u32;
    const unsigned country = ctx.r4.u32;
#if defined(UNLEASHED_RECOMP_DAY_STAGE_ARCADE)
    ctx.r5.u32 = 1;
#endif
    __imp__sub_8256E9F0(ctx, base);
#if defined(UNLEASHED_RECOMP_DAY_STAGE_ARCADE)
    if (country < 9) ApplyCatalog(ctx, base, owner, country);
    if (country < 9) ArcadeCountryCaption::country.store(country);
#endif
}

PPC_FUNC(sub_82573F88)
{
#if defined(UNLEASHED_RECOMP_DAY_STAGE_ARCADE)
    if (insideWorldMap && ctx.r3.u32 == currentCore)
    {
        ctx.r3.u64 = ArcadeNative::countryOrder[countryIndex];
        return;
    }
#endif
    __imp__sub_82573F88(ctx, base);
}

void ArcadeWorldMapUpdate(PPCContext& ctx, uint8_t* base)
{
#if defined(UNLEASHED_RECOMP_DAY_STAGE_ARCADE)
    const uint32_t owner = ctx.r3.u32;
    auto* input = SWA::CInputState::GetInstance();
    auto* pad = input ? &const_cast<SWA::SPadState&>(input->GetPadState()) : nullptr;
    const SWA::SPadState savedPad = pad ? *pad : SWA::SPadState{};
    // Square is never a time-change command in the arcade world map, even
    // during entry/exit transitions. Restore the original pad after this frame
    // so this does not disable Square's normal gameplay actions.
    if (pad)
    {
        pad->TappedState = uint32_t(pad->TappedState) & ~uint32_t(SWA::eKeyState_X);
        pad->DownState = uint32_t(pad->DownState) & ~uint32_t(SWA::eKeyState_X);
        pad->ReleasedState = uint32_t(pad->ReleasedState) & ~uint32_t(SWA::eKeyState_X);
        pad->UpState = uint32_t(pad->UpState) | uint32_t(SWA::eKeyState_X);
    }
    const uint32_t state = PPC_LOAD_U32(owner + 0x94);
    const uint32_t mission = PPC_LOAD_U32(owner + 0x80);
    if (const auto cursor = PPC_LOAD_U32(owner + 0x60))
    {
        PPC_STORE_U32(cursor + 0x34, 0);
        PPC_STORE_U32(cursor + 0x38, 0);
        base[cursor + 0x3C] = 0;
    }
    if (state == 3 && mission && pad)
    {
        {
            const bool previous = pad->IsTapped(SWA::eKeyState_LeftBumper);
            const bool next = pad->IsTapped(SWA::eKeyState_RightBumper);
            if (previous || next)
            {
                ArcadeCountryCaption::direction = previous ? -1 : 1;
                countryIndex = (countryIndex + (previous ? 8 : 1)) % 9;
                const unsigned country = ArcadeNative::countryOrder[countryIndex];
                PPC_STORE_U32(owner + 0xBC, country);
                PPC_STORE_U32(owner + 0xA4, country);
                const PPCContext saved = ctx;
                ctx.r3.u32 = mission;
                ctx.r4.u32 = country;
                ctx.r5.u32 = 1;
                sub_82570610(ctx, base);
                placeText(base, mission);
                ctx = saved;
                *pad = {};
            }
            else if (!OptionsMenu::s_isVisible)
                pendingListPress = PPC_LOAD_U32(mission + 0x38);
            pad->TappedState = uint32_t(pad->TappedState) & ~uint32_t(SWA::eKeyState_B);
            pad->DownState = uint32_t(pad->DownState) & ~uint32_t(SWA::eKeyState_B);
            pad->ReleasedState = uint32_t(pad->ReleasedState) & ~uint32_t(SWA::eKeyState_B);
            pad->UpState = uint32_t(pad->UpState) | uint32_t(SWA::eKeyState_B);
        }
    }
    // Only the native stage-list state may consume navigation. The rest of the
    // world-map frame continues animating but cannot rotate/pick the globe.
    nativeListPad = pad ? *pad : SWA::SPadState{};
    isolateWorldMapInput = state <= 3;
    if (pad && isolateWorldMapInput) *pad = {};
    insideWorldMap = true;
    __imp__sub_8258B558(ctx, base);
    pendingListPress = 0;
    for (const auto& entry : cachedInputs)
        memcpy(base + entry.address, entry.bytes.data(), entry.bytes.size());
    cachedInputs.clear();
    insideWorldMap = false;
    isolateWorldMapInput = false;
    if (pad) *pad = savedPad;

    // Wait for the retail resources before using its own Select Stage transition.
    const PPCContext saved = ctx;
    ctx.r3.u32 = owner;
    sub_8315CF68(ctx, base);
    const uint32_t context = ctx.r3.u32;
    currentCore = context ? PPC_LOAD_U32(context + 0x178) : 0;
    if (currentCore && PPC_LOAD_U32(owner + 0x60) && PPC_LOAD_U32(owner + 0x68) &&
        PPC_LOAD_U32(owner + 0x80) && PPC_LOAD_U32(owner + 0x94) == 1)
    {
        const unsigned country = ArcadeNative::countryOrder[countryIndex];
        PPC_STORE_U32(owner + 0xBC, country);
        PPC_STORE_U32(owner + 0xA4, country);
        ctx.r3.u32 = owner;
        ctx.r4.u32 = 0;
        sub_82588A08(ctx, base);
        ctx.r3.u32 = owner;
        ctx.r4.u32 = 3;
        sub_82589670(ctx, base);
        LOGFN("Arcade native: opened country {} directly", country);
    }
    if (restoration.owner==owner && state==4 && base[restoration.context+464]) {
        // Story mode would advance to a hub here. Arcade goes back to the
        // same country's stage list, with the island at its resting pose.
        base[restoration.context+464]=0;
        PPC_STORE_U32(restoration.core+132,0xffffffffu);
        // Restoration clears the map markers. Rebuild them on the next
        // normal pass through CWorldMapCore::Setup (82576630).
        base[restoration.core+157]=0;
        progress.moving=0;
        restoration={};
        ctx=saved;
        ctx.r3.u32=owner;
        __imp__sub_8258AA08(ctx,base);
        const auto id = ArcadeNative::countryOrder[countryIndex];
        returnTarget.store(ArcadeGlobe::frameCountry(countryOrbit(base,currentCore,id),id),
                           std::memory_order_relaxed);
    }
    const bool browsing = PPC_LOAD_U32(owner + 0x94) == 3;
    if (browsing && mission)
    {
        placeText(base, mission);
        // The transition tick submits the name a frame before the stage
        // panels and their flag. Reveal them together on the first list tick.
        ArcadeCountryCaption::SetVisible(state == 3);
    }
    else displayedOrbit.store({}, std::memory_order_relaxed);
    const auto selected = ArcadeNative::countryOrder[countryIndex];
    const auto destination = browsing ? countryOrbit(base, currentCore, selected) : ArcadeGlobe::Angles{};
    orbitTarget.store(ArcadeGlobe::frameCountry(destination, selected), std::memory_order_relaxed);
    if (browsing) returnTarget.store({}, std::memory_order_relaxed);
    ArcadeCountryCaption::marker.store(ArcadeGlobe::project(displayedOrbit.load(std::memory_order_relaxed),
        destination, selected, 23.f), std::memory_order_relaxed);
    ctx = saved;
#else
    __imp__sub_8258B558(ctx, base);
#endif
}

PPC_FUNC(sub_82589AE0)
{
#if defined(UNLEASHED_RECOMP_DAY_STAGE_ARCADE)
    auto* input = SWA::CInputState::GetInstance();
    auto* pad = input ? &const_cast<SWA::SPadState&>(input->GetPadState()) : nullptr;
    const auto saved = pad ? *pad : SWA::SPadState{};
    if (pad && isolateWorldMapInput) *pad = nativeListPad;
    insideNativeStageList = true;
    __imp__sub_82589AE0(ctx, base);
    insideNativeStageList = false;
    if (pad) *pad = saved;
#else
    __imp__sub_82589AE0(ctx, base);
#endif
}

// Redirect the native transition before a globe-selection frame is interactive.
PPC_FUNC(sub_82589670)
{
#if defined(UNLEASHED_RECOMP_DAY_STAGE_ARCADE)
    const uint32_t owner = ctx.r3.u32;
    if (ctx.r4.u32 == 1 && PPC_LOAD_U32(owner + 0x94) != 3 && PPC_LOAD_U32(owner + 0x60) &&
        PPC_LOAD_U32(owner + 0x68) && PPC_LOAD_U32(owner + 0x80))
    {
        const unsigned country = ArcadeNative::countryOrder[countryIndex];
        PPC_STORE_U32(owner + 0xBC, country);
        PPC_STORE_U32(owner + 0xA4, country);
        ctx.r4.u32 = 3;
    }
#endif
    __imp__sub_82589670(ctx, base);
#if defined(UNLEASHED_RECOMP_DAY_STAGE_ARCADE)
    if (PPC_LOAD_U32(owner + 0x94) != 3) ArcadeCountryCaption::SetVisible(false);
#endif
}
