import sys
import unittest
from pathlib import Path
import xml.etree.ElementTree as ET

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from arcade_on_foot import convert


class DayRoutes(unittest.TestCase):
    def test_whale_handoff(self):
        fixture = (b"<SetObject>" +
                   b"<BobsleighEndCollision><SetObjectID>2175</SetObjectID></BobsleighEndCollision>" +
                   b"<Whale><SetObjectID>2670</SetObjectID></Whale>" +
                   b"<JumpBoard3D><SetObjectID>2672</SetObjectID><OutOfControl>4</OutOfControl></JumpBoard3D>" +
                   (b"\n        <Ring/>" * 600) + b"</SetObject>")
        patched = convert(fixture, (2175,))
        self.assertEqual(len(patched), len(fixture))
        root = ET.fromstring(patched)
        self.assertIsNone(root.find("BobsleighEndCollision"))
        self.assertEqual(root.findtext("Whale/SetObjectID"), "2670")
        self.assertEqual(root.findtext("JumpBoard3D/OutOfControl"), "5")
        tail, water = root.findall("JumpCollision")
        self.assertGreater(float(tail.findtext("OutOfControl")), 3)
        self.assertLess(float(tail.findtext("Position/x")), float(water.findtext("Position/x")))
        self.assertEqual(tail.findtext("ImpulseSpeedOnNormal"), tail.findtext("ImpulseSpeedOnBoost"))
        self.assertLessEqual(float(water.findtext("ImpulseSpeedOnBoost")), 1)
        self.assertEqual(len(root.findall("FallDeadCollision")), 2)
        self.assertIsNotNone(root.find("SonicStopCollision"))

    def test_dynamic_coaster_is_preserved(self):
        data = (b"<SetObject><Egg_Coaster><SetObjectID>22416</SetObjectID></Egg_Coaster>"
                b"<Bobsleigh><SetObjectID>2001</SetObjectID></Bobsleigh></SetObject>")
        patch = convert(data, (2001,))
        self.assertEqual(ET.fromstring(patch).findtext("Egg_Coaster/SetObjectID"), "22416")
        self.assertNotIn(b"Bobsleigh", patch)
        self.assertNotIn(b"JumpCollision", patch)
        with self.assertRaises(ValueError):
            convert(data, (2014,))
