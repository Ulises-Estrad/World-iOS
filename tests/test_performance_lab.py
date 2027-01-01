from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from performance_lab import SETTINGS, frame_reasons, group_key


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
