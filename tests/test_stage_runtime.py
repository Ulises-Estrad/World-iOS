import unittest

from Package79 import STAGE_ROUTES, verify_stage_routes


class StageRuntimeTests(unittest.TestCase):
    legacy = b"<Archive>BossEggDragoon</Archive>"
    keys = tuple(key for route in STAGE_ROUTES for key in route)

    def test_current_routes_do_not_need_a_constant_xml_string(self):
        binary = b"\0".join(self.keys)
        self.assertNotIn(self.legacy, binary)
        self.assertEqual(len(STAGE_ROUTES), 6)
        self.assertEqual(len(set(self.keys)), 13)
        verify_stage_routes(binary, "1.0.23")
        verify_stage_routes(self.legacy + binary, "1.0.24")

    def test_old_xml_cannot_mask_a_missing_route_or_asset(self):
        for omitted in self.keys:
            with self.subTest(marker=omitted):
                binary = self.legacy + b"\0".join(k for k in self.keys if k != omitted)
                with self.assertRaisesRegex(ValueError, omitted.decode()):
                    verify_stage_routes(binary, "1.0.23")

    def test_keep_existing_recovery_packages_compatible(self):
        verify_stage_routes(self.legacy, "1.0.22")
        with self.assertRaises(ValueError):
            verify_stage_routes(b"GoToEggManLandBoss", "1.0.22")

    def test_incomplete_version_cannot_enable_legacy_path(self):
        with self.assertRaises(ValueError):
            verify_stage_routes(self.legacy, "1.0")
