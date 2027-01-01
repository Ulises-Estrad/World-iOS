from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from performance_lab import SETTINGS, encounter_name, frame_reasons, group_key, summarize


class EncounterWindows(unittest.TestCase):
    def sample(self, **extra):
        return {
            "prefix": dict(build="test", stage="BossEggDragoon", profile="retry",
                           paused="false", loading="false", suspended="false"),
            "data": dict(dict.fromkeys(SETTINGS, "1"), frames="300", elapsed_s="5",
                         mixed_stage="false", paused_seen="false", loading_seen="false",
                         epoch_start="4", epoch_end="4", thermal="2", memory_valid="true",
                         footprint_bytes="1000", frame_p95_ms="17", frame_max_ms="19", **extra),
            "source_sha": "test",
            "bundle_version": "89",
        }

    def test_shared_arena_and_old_logs(self):
        labels = ("titan", "mother", "master", "guardian", "phoenix", "egg_dragoon")
        groups = {group_key(self.sample(boss=name)) for name in labels}
        self.assertEqual(len(groups), len(labels))
        self.assertNotIn(group_key(self.sample()), groups)
        self.assertFalse(frame_reasons(self.sample()))
        self.assertFalse(frame_reasons(self.sample(boss="master", mixed_boss="false")))

    def test_named_stages_and_the_legacy_shared_pack(self):
        self.assertEqual(encounter_name("BossEggDragoon", "titan"), "Titan")
        self.assertEqual(encounter_name("BossEggDragoon", "egg_dragoon"), "Egg Dragoon")
        self.assertEqual(encounter_name("BossEggDragoon", "unreported"), "Shared Super Sonic arena")
        for suffix, boss, name in (("Titan", "titan", "Titan"), ("Mother", "mother", "Big Mother"),
                                   ("Master", "master", "Master"), ("Phoenix", "phoenix", "Dark Gaia Phoenix"),
                                   ("Guardian", "guardian", "Dark Guardian")):
            r = self.sample(boss=boss)
            r["prefix"]["stage"] = "BossSuper" + suffix
            self.assertEqual(encounter_name(r["prefix"]["stage"], "unreported"), name)
            self.assertFalse(frame_reasons(r))
            r["data"]["boss"] = "egg_dragoon"
            self.assertIn("boss_stage_mismatch", frame_reasons(r))

    def test_exclude_handoffs_and_rank(self):
        self.assertIn("mixed_boss", frame_reasons(self.sample(mixed_boss="true")))
        self.assertIn("results", frame_reasons(self.sample(boss="results")))
        self.assertNotEqual(group_key(self.sample(boss="gaia_shield")),
                            group_key(self.sample(boss="gaia_duel")))


class SimultaneousEvents(unittest.TestCase):
    @staticmethod
    def line(kind, data, ms=2000, loading="false"):
        return (f"IOS-LAB v1 build=test session=1 profile=retry monotonic_ms={ms} "
                f"stage=ActD_MykonosAct3 paused=false suspended=false loading={loading} "
                f"{kind} v1 {data}")

    def window(self, frames=300):
        settings = " ".join(f"{key}=1" for key in SETTINGS)
        return self.line("IOS-EXPERIMENT-FRAME",
                         f"{settings} frames={frames} elapsed_s=5 thermal=1 mixed_stage=false "
                         "loading_seen=false paused_seen=false epoch_start=3 epoch_end=3 "
                         "memory_valid=true footprint_bytes=10 frame_max_ms=20 frame_p95_ms=17", 6000)

    def test_paced_profile_is_recognized_and_kept_separate(self):
        old = self.window()
        paced = old.replace("profile=retry ", "profile=retry-paced ").replace("session=1 ", "session=2 ")
        report = summarize([old, paced])
        self.assertEqual(report["accepted_windows"], 2)
        self.assertEqual(len(report["groups"]), 2)

    def test_same_millisecond_keeps_both_phase_changes(self):
        stage = self.line("IOS-LAB-PHASE", "event=stage")
        load = self.line("IOS-LAB-PHASE", "event=loading", loading="true")
        self.assertEqual(summarize([stage, self.window()])["accepted_windows"], 1)
        for events in ((stage, load), (load, stage)):
            report = summarize([*events, stage, self.window()])
            self.assertEqual(report["parsed_records"], 3)
            self.assertEqual(report["duplicate_records_ignored"], 1)
            self.assertEqual(report["conflicting_record_keys"], 0)
            self.assertEqual(report["accepted_windows"], 0)
            self.assertEqual(report["excluded_reasons"]["context_transition_in_window"], 1)

    def test_shader_ordinals_and_repeated_lines(self):
        a = self.line("IOS-SHADER-FALLBACK", "hash=AA ordinal=9 compile_ms=54")
        b = self.line("IOS-SHADER-FALLBACK", "hash=BB ordinal=10 compile_ms=0.38")
        report = summarize([a, b, b])
        self.assertEqual(report["parsed_records"], 2)
        self.assertEqual(report["duplicate_records_ignored"], 1)
        self.assertEqual(report["conflicting_record_keys"], 0)
        self.assertEqual(summarize([b, b.replace("0.38", "12")])["conflicting_record_keys"], 1)

    def test_reject_conflicting_frame_counts(self):
        report = summarize([self.window(), self.window(299)])
        self.assertEqual(report["conflicting_record_keys"], 1)
        self.assertEqual(report["accepted_windows"], 0)
        self.assertEqual(report["excluded_reasons"]["conflicting_duplicate"], 1)

    def test_profile_counters_and_adjacent_samples(self):
        a = self.window() + (" day_budget_frames=75 shield_budget_frames=0 acquire_over16ms=17"
                             " slowest_offset_ms=4800 slowest_update_ms=3 slowest_render_ms=15")
        b = self.window().replace("monotonic_ms=6000", "monotonic_ms=11000")
        b = b.replace("frame_max_ms=20", "frame_max_ms=83.4") + (
            " day_budget_frames=20 shield_budget_frames=0 acquire_over16ms=8"
            " slowest_offset_ms=805 slowest_update_ms=76.6 slowest_render_ms=6.2"
            " slowest_wait_ms=0 slowest_fence_ms=nan slowest_gpu_async_ms=-1")
        group, = summarize([b, a])["groups"]
        self.assertEqual(group["day_budget_frames"], 95)
        self.assertEqual(group["shield_budget_frames"], 0)
        self.assertEqual(group["acquire_over16ms"], 25)
        self.assertEqual(group["slowest_adjacent_samples"], {
            "session": "1", "monotonic_ms": 6805, "update_ms": 76.6, "render_ms": 6.2, "wait_ms": 0})

    def test_director_costs_only_from_the_longest_valid_interval(self):
        first = self.window() + " slowest_offset_ms=120 update_cpu_ms=9 render_cpu_ms=4"
        second = (self.window().replace("monotonic_ms=6000", "monotonic_ms=11000")
                  .replace("frame_max_ms=20", "frame_max_ms=65") +
                  " slowest_offset_ms=4600 slowest_update_ms=51.8 slowest_render_ms=6.3"
                  " update_cpu_ms=14.5 update_contention_ms=18 update_upload_ms=8"
                  " render_cpu_ms=-1 render_contention_ms=nan render_upload_ms=0")
        group, = summarize([first, second])["groups"]
        self.assertEqual(group["slowest_adjacent_samples"], {
            "session": "1", "monotonic_ms": 10600, "update_ms": 51.8, "render_ms": 6.3,
            "update_cpu_ms": 14.5, "update_contention_ms": 18, "update_upload_ms": 8,
            "render_upload_ms": 0})

    def test_full_interval_and_independent_writer(self):
        window = self.window() + (
            " slowest_offset_ms=100 interval_outside_ms=7 interval_prepare_ms=1"
            " interval_drain_ms=2 interval_swap_ms=1 interval_retire_ms=0.2"
            " interval_pace_ms=8.7 interval_report_ms=0.1 writer_peak_ms=246.4 writer_drops=0")
        group, = summarize([window])["groups"]
        self.assertAlmostEqual(sum(group["slowest_interval_ms"].values()), 20)
        self.assertEqual(group["slowest_interval_ms"]["outside"], 7)
        self.assertEqual(group["writer_peak_ms"], 246.4)
        self.assertEqual(group["writer_drops_seen"], 0)
        for invalid in ("", "-1", "4", "nan"):
            bad, = summarize([window.replace("drain_ms=2", "drain_ms=" + invalid)])["groups"]
            self.assertNotIn("slowest_interval_ms", bad)
        old, = summarize([self.window()])["groups"]
        for key in ("slowest_interval_ms", "writer_peak_ms", "writer_drops_seen"):
            self.assertNotIn(key, old)

    def test_event_loop_counts_use_the_whole_window(self):
        a = self.window() + " event_pumps=1800 native_waits=1790"
        b = (self.window().replace("monotonic_ms=6000", "monotonic_ms=11000")
             + " event_pumps=1600 native_waits=1570")
        group, = summarize([a, b])["groups"]
        self.assertEqual(group["event_pumps_per_s"], 340)
        self.assertEqual(group["native_waits_per_s"], 336)
        legacy, = summarize([self.window()])["groups"]
        self.assertNotIn("event_pumps_per_s", legacy)

    def test_missing_timing_stays_missing(self):
        group, = summarize([self.window()])["groups"]
        self.assertNotIn("slowest_adjacent_samples", group)
        self.assertNotIn("day_budget_frames", group)
        bad = self.window() + (" day_budget_frames=301 shield_budget_frames=-1 acquire_over16ms=4.5"
                               " slowest_offset_ms=6100 slowest_update_ms=7")
        group, = summarize([bad])["groups"]
        for name in ("day_budget_frames", "shield_budget_frames", "acquire_over16ms",
                     "slowest_adjacent_samples"):
            self.assertNotIn(name, group)

    def test_missing_window_disables_totals(self):
        a = self.window() + " day_budget_frames=39 slowest_offset_ms=3000 slowest_update_ms=13"
        b = self.window().replace("monotonic_ms=6000", "monotonic_ms=11000")
        group, = summarize([a, b.replace("frame_max_ms=20", "frame_max_ms=56")])["groups"]
        self.assertNotIn("day_budget_frames", group)
        self.assertNotIn("slowest_adjacent_samples", group)
