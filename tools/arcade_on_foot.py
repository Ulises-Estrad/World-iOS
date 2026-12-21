"""Build the on-foot day-stage overrides from the pinned Arcade data.

Keep the original terrain, path, autorun, dash panels, cameras and goals.
Keep the coaster launch. Adapt the first whale's ramp and tail to a runner.
"""
import argparse
import hashlib
import math
from pathlib import Path
import re
import struct
import xml.etree.ElementTree as ET


STAGES = {
    "game/#ActD_Snow.ar.00": {
        "Base.set.xml": (2175, 2312),
        "Hard.set.xml": (),
        "Mission_Snow_S10_20.set.xml": (13024,),
        "Normal.set.xml": (2140,),
        "VeryHard.set.xml": (13036,),
    },
    "game/#Act_EggmanLand.ar.00": {"BaseSonic.set.xml": (2001, 2003, 2014, 2284)},
    "dlc/Holoska Adventure Pack/#ActD_SubSnow_04.ar.00": {"DLC.set.xml": (2140, 2175, 2312)},
    "dlc/Holoska Adventure Pack/#ActD_SubSnow_05.ar.00": {
        "Sub_Layer1_Set.set.xml": (32305, 32378, 32379, 32415, 32454, 32546),
    },
}
LOOSE = {
    f"mods/DayStageArcade/work/{Path(name).stem.split('.')[0][1:]}/{entry}": (name, entry)
    for name, sets in STAGES.items() for entry in sets
    if entry not in {"Base.set.xml", "VeryHard.set.xml", "Hard.set.xml", "Mission_Snow_S10_20.set.xml"}
}
OBJECT = re.compile(rb"<(Bobsleigh(?:EndCollision)?)>.*?</\1>", re.S)


def remove_sleds(data, expected):
    root = ET.fromstring(data)
    ids = [int(node.findtext("SetObjectID")) for node in root
           if node.tag in {"Bobsleigh", "BobsleighEndCollision"}]
    if root.tag != "SetObject" or sorted(ids) != sorted(expected):
        raise ValueError(f"Unexpected sled IDs {ids}, expected {expected}")
    result, count = OBJECT.subn(lambda m: re.sub(rb"[^\r\n]", b" ", m[0]), data)
    if count != len(expected) or b"<Bobsleigh" in result or len(result) != len(data):
        raise ValueError("Incomplete object removal")
    removed = set(map(str, ids))
    for node in ET.fromstring(result).iter():
        if "ID" in node.tag and node.text and node.text.strip() in removed:
            raise ValueError(f"Remaining reference to sled in {node.tag}")
    return result


def whale_route(data, hard):
    """Use the stage's collision actions so the game owns physics and inputs."""
    capacity = len(data)
    root = ET.fromstring(data)
    ids = {n.findtext("SetObjectID") for n in root}
    if any(str(num) in ids for num in range(64332, 64338)):
        raise ValueError("Whale exit object ID already in use")

    def trigger(tag, number, xyz, rotation, **settings):
        node = ET.Element(tag)
        for key, value in dict(GroundOffset=0, **settings).items():
            ET.SubElement(node, key).text = str(value)
        for name, values in (("Position", (1, *xyz)), ("Rotation", rotation)):
            sub = ET.SubElement(node, name)
            for key, val in zip("wxyz", values):
                ET.SubElement(sub, key).text = str(val)
        ET.SubElement(node, "SetObjectID").text = str(number)
        return ET.tostring(node, encoding="utf-8")

    def impulse(number, xyz, rotation, width, height, speed, pitch, hold):
        return trigger("JumpCollision", number, xyz, rotation, Collision_Height=height,
                       Collision_Width=width, ImpulseSpeedOnBoost=speed, ImpulseSpeedOnNormal=speed,
                       IsStartVelocityConstant="true", OutOfControl=hold, Pitch=pitch,
                       SpeedMin=0, m_IsGroundOnly="false")

    # Whale 2670 calls tailup at x=-1216. The animated point_jump starts
    # rising at x=-1218. Use its measured lift for the first 13 frames,
    # then let gravity bring Sonic down at the start of the 2D shelf.
    # The Hard board sends him along a line about four units to the side.
    heading = math.radians(-96.0 if hard else -94.95) / 2
    toward_ice = (math.cos(heading), 0, math.sin(heading), 0)
    across = (0.70710678, 0, -0.70710678, 0)
    exit_nodes = [
        impulse(64332, (-1217.7, -352, -1690), toward_ice, 60, 63, 258, 47, 1.2),
        # Cross 3D-to-2D switch 2152 and roll over dash panel 2638.
        impulse(64337, (-1248.4, -320, -1690), toward_ice, 60, 42, 96, 22.35, 1.86),
        # The missed-ramp line is underwater relative to the valid arc.
        # Scrub boost momentum first so the fall is vertical at the wall.
        impulse(64333, (-810, -361, -1701), across, 250, 34, 1, 7, 1),
        trigger("SonicStopCollision", 64334, (-814, -361, -1701), (0.70710678, 0, 0.70710678, 0),
                Height=35, Length=4, Width=270),
        trigger("FallDeadCollision", 64335, (-920, -361, -1701), across,
                Collision_Height=46, Collision_Width=700),
        trigger("FallDeadCollision", 64336, (-811, -366, -1701), (0.70710678, 0.70710678, 0, 0),
                Collision_Height=36, Collision_Width=700),
    ]
    # Keep the original 2D switch. Settle onto its path over the five frames
    # before the first panel, and view the rising fluke from the side.
    camera = {
        "2152": {"m_PathEaseTime": 0.08},
        "2675": {"Ease_Time_Enter": 0.88, "Ease_Time_Leave": 1.1, "Collision_Width": 172,
                 "Position/x": -1207},
        "2676": dict(Distance=28, Pitch=26, Yaw=-161, TargetOffset_Up=1),
    }

    def frame_tail(match):
        node = ET.fromstring(match[0])
        values = camera.get(node.findtext("SetObjectID"))
        if values is None:
            return match[0]
        for attr, value in values.items():
            node.find(attr).text = str(value)
        return ET.tostring(node, encoding="utf-8")

    data = re.sub(rb"<(ChangeVolumeCamera|ObjCameraParallel|ChangeMode_3Dto2D)>.*?</\1>", frame_tail, data, flags=re.S)
    output = data.replace(b"</SetObject>", b"\n".join(exit_nodes) + b"\n</SetObject>")
    # Only consume indentation. The AR directory and subsequent offsets stay intact.
    output = re.sub(rb"\n +<", b"\n<", output, count=2000)
    if len(output) > capacity or len(ET.fromstring(output)) != len(root) + len(exit_nodes):
        raise ValueError("Whale launch does not fit in original layer")
    return output.ljust(capacity, b" ")


def convert(data, expected):
    layer = remove_sleds(data, expected)
    if 2175 in expected:
        layer = whale_route(layer, hard=2140 in expected)
    if 2175 in expected and 2140 in expected:
        # The Hard route used the sled as a weapon on landing. Keep both
        # robots on the shelf but clear its center line until control returns.
        def flank(match):
            item = match[0]
            key = ET.fromstring(item).findtext("SetObjectID")
            if key == "23237":
                return item.replace(b"<z>-1702.11</z>", b"<z>-1697.45</z>")
            if key == "23238":
                return item.replace(b"<z>-1702.05</z>", b"<z>-1706.65</z>")
            return item
        layer = re.sub(rb"<eFighter>.*?</eFighter>", flank, layer, flags=re.S)
    # Cover the whole run along the back. The fin and landing impulses
    # replace this lock, then the original dash panel returns control.
    def board(match):
        item = match[0]
        key = ET.fromstring(item).findtext("SetObjectID")
        if key in {"2672", "13072", "2847", "2848", "2849"}:
            return item.replace(b"<OutOfControl>4</OutOfControl>", b"<OutOfControl>8</OutOfControl>")
        return item
    result = re.sub(rb"<JumpBoard3D>.*?</JumpBoard3D>", board, layer, flags=re.S)
    if len(result) != len(data):
        raise ValueError("Stage offsets changed")
    return result


def patch_archive(data, expected):
    if data[:12] != struct.pack("<III", 0, 16, 20):
        raise ValueError("Expected an uncompressed Arcade set archive")
    out, edits = bytearray(data), {}
    pos = 16
    while pos < len(data):
        length, size, offset = struct.unpack_from("<III", data, pos)
        if offset <= 20 or offset + size > length or pos + length > len(data):
            raise ValueError("Invalid archive entry")
        name = data[pos+20:data.index(0, pos+20, pos+offset)].decode()
        start = pos + offset
        if name in expected:
            if name in edits:
                raise ValueError("Duplicate set layer")
            edits[name] = convert(data[start:start+size], expected[name])
            out[start:start+size] = edits[name]
        elif name.endswith(".set.xml") and b"<Bobsleigh" in data[start:start+size]:
            raise ValueError(f"Unexpected sled layer {name}")
        pos += length
    if edits.keys() != expected.keys():
        raise ValueError("Missing set layer")
    return out, edits


def build(source, destination):
    manifest = Path(__file__).resolve().parents[1] / "arcade/content.sha256"
    hashes = {name: digest for digest, name in
              (line.split("  ", 1) for line in manifest.read_text(encoding="utf-8").splitlines())}

    def read(name):
        data = (source / name).read_bytes()
        if hashlib.sha256(data).hexdigest() != hashes[name]:
            raise ValueError(f"Unexpected base data for {name}")
        return data

    changed, layers = {}, {}
    for name, sets in STAGES.items():
        changed[name], layers[name] = patch_archive(read(name), sets)
    for name, (archive, entry) in LOOSE.items():
        changed[name] = convert(read(name), STAGES[archive][entry])
        if changed[name] != layers[archive][entry]:
            raise ValueError(f"Mismatched loose and baked set {entry}")
    destination.mkdir(parents=True, exist_ok=False)
    for name, data in changed.items():
        target = destination / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
    (destination / "on_foot.sha256").write_text("".join(
        f"{hashlib.sha256(data).hexdigest()}  {name}\n" for name, data in sorted(changed.items())
    ), encoding="ascii", newline="\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    build(args.source, args.destination)
