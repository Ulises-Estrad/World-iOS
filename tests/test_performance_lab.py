from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from performance_lab import SETTINGS, frame_reasons, group_key, summarize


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
