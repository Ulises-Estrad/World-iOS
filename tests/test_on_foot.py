import math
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
                   b"<ChangeMode_3Dto2D><SetObjectID>2152</SetObjectID><m_PathEaseTime>1</m_PathEaseTime></ChangeMode_3Dto2D>" +
                   b"<JumpBoard3D><SetObjectID>2672</SetObjectID><OutOfControl>4</OutOfControl></JumpBoard3D>" +
                   (b"\n        <Ring/>" * 800) + b"</SetObject>")
        patched = convert(fixture, (2175,))
        self.assertEqual(len(patched), len(fixture))
        root = ET.fromstring(patched)
        self.assertIsNone(root.find("BobsleighEndCollision"))
        self.assertEqual(root.findtext("Whale/SetObjectID"), "2670")
        self.assertEqual(root.findtext("JumpBoard3D/OutOfControl"), "8")
        self.assertLess(float(root.findtext("ChangeMode_3Dto2D/m_PathEaseTime")), 0.1)
        tail, coast, water = root.findall("JumpCollision")
        # The first lift must wait for the tailup marker, even with boost.
        self.assertAlmostEqual(float(tail.findtext("Position/x")), -1217.7)
        self.assertLess(float(coast.findtext("Position/x")), float(tail.findtext("Position/x")))
        self.assertLess(float(tail.findtext("Position/x")), float(water.findtext("Position/x")))
        for obj in [tail, coast]:
            self.assertEqual(obj.findtext("ImpulseSpeedOnNormal"), obj.findtext("ImpulseSpeedOnBoost"))
        # At 60 Hz the fluke rises by about 39 units in the first 13 ticks.
        vy = float(tail.findtext("ImpulseSpeedOnNormal")) * math.sin(math.radians(float(tail.findtext("Pitch"))))
        self.assertAlmostEqual(vy * 13/60 - 17.5 * (13/60)**2, 39, delta=2)
        # From the measured end of the lift to the first panel on the ice.
        speed = float(coast.findtext("ImpulseSpeedOnNormal"))
        pitch = math.radians(float(coast.findtext("Pitch")))
        yaw = 2 * math.asin(float(coast.findtext("Rotation/y")))
        flight = (-1407.54 - float(coast.findtext("Position/x"))) / (speed * math.cos(pitch) * math.sin(yaw))
        self.assertGreaterEqual(float(coast.findtext("OutOfControl")), flight)
        self.assertAlmostEqual(-312.5 + speed * math.sin(pitch) * flight - 17.5 * flight**2, -302.64, delta=2)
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
