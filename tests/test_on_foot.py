import math
import sys
import unittest
from pathlib import Path
import xml.etree.ElementTree as ET

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from arcade_on_foot import CHUTE_HAZARDS, CIRCUIT, EGG, HARD, SNOW, clear_chute, convert, on_foot_layer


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

    def test_chute_layers(self):
        for (archive, name), grouped in CHUTE_HAZARDS.items():
            with self.subTest(archive=archive, name=name):
                objects = [f"<{tag}><SetObjectID>{number}</SetObjectID><Type>Snow_ThornCylinder</Type>"
                           f"{' ' * 310}</{tag}>" for tag, ids in grouped.items() for number in ids]
                kept = ("<eFighter><SetObjectID>23237</SetObjectID></eFighter>"
                        "<Laser><SetObjectID>119</SetObjectID></Laser>")
                layer = ("<SetObject>" + kept + "".join(objects) + "</SetObject>").encode()
                out = clear_chute(layer, archive, name)
                self.assertEqual(len(out), len(layer))
                self.assertIn(kept.encode(), out)
                root = ET.fromstring(out)
                gate = archive == EGG and name == "BaseSonic.set.xml"
                self.assertEqual(len(root), 2 + int(gate))
                if gate:
                    self.assertEqual(root.findtext("PointMarker/SetObjectID"), "64338")
                    self.assertEqual(root.findtext("PointMarker/Position/y"), "-27.45")
                with self.assertRaises(ValueError):
                    clear_chute(layer.replace(objects[0].encode(), b""), archive, name)
                if "ObjectPhysics" in grouped:
                    with self.assertRaises(ValueError):
                        clear_chute(layer.replace(b"Snow_ThornCylinder", b"Barrel"), archive, name)

    def test_side_view_hazards_stay_on_foot(self):
        # After the whale, and the two side-view stretches of the ice circuit.
        spike_rows = set(range(2680, 2689))
        protected = {
            (SNOW, "Base.set.xml"): spike_rows,
            (SNOW, "Hard.set.xml"): {12890, 12894},
            (SNOW, "VeryHard.set.xml"): {12888, 12889, 12891, 12895, 12896, 12897},
            (HARD, "DLC.set.xml"): spike_rows | {23242, 23243, 23271},
            (CIRCUIT, "Sub_Layer1_Set.set.xml"): {32550, 32552, 32556, 42679},
        }
        for layer, keep in protected.items():
            with self.subTest(layer=layer):
                removed = set().union(*CHUTE_HAZARDS[layer].values())
                self.assertFalse(keep & removed)
                self.assertTrue(removed)

    def test_ice_board_reaches_dash_panel(self):
        def board(number, speed):
            return (f"<JumpBoard><SetObjectID>{number}</SetObjectID><AngleType>30</AngleType>"
                    f"<ImpulseSpeedOnNormal>{speed}</ImpulseSpeedOnNormal>"
                    f"<ImpulseSpeedOnBoost>{speed}</ImpulseSpeedOnBoost></JumpBoard>")

        for entry, target in [("Normal.set.xml", 2153), ("Hard.set.xml", 2854)]:
            with self.subTest(entry=entry):
                removed = "".join(f"<{tag}><SetObjectID>{number}</SetObjectID>"
                                  f"<Type>Snow_ThornCylinder</Type></{tag}>"
                                  for tag, ids in CHUTE_HAZARDS[SNOW, entry].items() for number in ids)
                if entry == "Normal.set.xml":
                    removed += "<Bobsleigh><SetObjectID>2140</SetObjectID></Bobsleigh>"
                fixture = ("<SetObject>" + board(target, 28) + board(2176, 28) + removed + "</SetObject>").encode()
                output = on_foot_layer(fixture, SNOW, entry)
                self.assertEqual(len(output), len(fixture))
                self.assertIn(board(target, 33).encode(), output)
                self.assertIn(board(2176, 28).encode(), output)
                with self.assertRaises(ValueError):
                    on_foot_layer(fixture.replace(board(target, 28).encode(), b""), SNOW, entry)

    def test_dynamic_coaster_is_preserved(self):
        data = (b"<SetObject><Egg_Coaster><SetObjectID>22416</SetObjectID></Egg_Coaster>"
                b"<Bobsleigh><SetObjectID>2001</SetObjectID></Bobsleigh></SetObject>")
        patch = convert(data, (2001,))
        self.assertEqual(ET.fromstring(patch).findtext("Egg_Coaster/SetObjectID"), "22416")
        self.assertNotIn(b"Bobsleigh", patch)
        self.assertNotIn(b"JumpCollision", patch)
        with self.assertRaises(ValueError):
            convert(data, (2014,))
