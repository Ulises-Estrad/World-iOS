"""Build the on-foot day-stage overrides from the pinned Arcade data.

Keep the original terrain, path, autorun, dash panels, cameras and goals.
Blank complete sled objects in both set sources, preserving archive offsets.
"""
import argparse
import hashlib
from pathlib import Path
import re
import struct
import xml.etree.ElementTree as ET


STAGES = {
    "game/#ActD_Snow.ar.00": {
        "Base.set.xml": (2175, 2312),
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
    if entry not in {"Base.set.xml", "VeryHard.set.xml", "Mission_Snow_S10_20.set.xml"}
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
            edits[name] = remove_sleds(data[start:start+size], expected[name])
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
        changed[name] = remove_sleds(read(name), STAGES[archive][entry])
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
