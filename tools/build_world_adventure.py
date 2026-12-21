"""Build the native title override from the owner’s extracted Title archive."""

import argparse
import hashlib
from pathlib import Path
import struct

from build_crossworlds_music import CueTable

SCENE = "ui_title.yncp"
BANK = "se_system_worldmap.csb"


def title_scene(data: bytes) -> bytes:
    if hashlib.sha256(data).hexdigest() != "4f92092df8b88596fb50c471acd77174b275b92ad7d34ed49f143f34ed7e6496":
        raise ValueError("Unexpected Title scene revision")
    result = bytearray(data)
    scene = memoryview(result)[0x28:]

    def word(offset):
        return struct.unpack_from(">I", scene, offset)[0]

    def text(offset):
        start = word(offset) + 0x28
        return data[start:data.index(0, start)].decode("ascii")

    # Both scenes ship in the same nCPJ. Redirect the Western scene name
    # to the World Adventure scene, leaving every menu and prompt localized.
    root = word(0x10)
    names = word(root + 8)
    lookup = {text(i): i + 4 for i in range(names, names + word(root)*8, 8)}
    world = word(lookup["title_2"])
    struct.pack_into(">I", scene, lookup["title_1"], world)
    title = word(word(root + 4) + 4*world)
    groups = word(title + 0x28)
    start = word(title + 0x30)
    nodes = {text(i): (word(i+4), word(i+8)) for i in range(start, start + word(title+0x2C)*12, 12)}
    for name in ("txt_KANA", "txt_tm", "halo"):
        group, index = nodes[name]
        cast = word(word(groups + 16*group + 4) + 4*index)
        # Collapse only the sprite rectangle, keeping the node, indices
        # and all three animation tracks valid, including the exit.
        scene[cast+12:cast+44] = bytes(32)
    return bytes(result)


def title_audio(data: bytes) -> bytes:
    if hashlib.sha256(data).hexdigest() != "c6d0664030ab59c01c6b0f7017781f989b2ebb7f9748b823d0d073a94728c791":
        raise ValueError("Unexpected world map bank revision")
    elements = CueTable(CueTable(data).blob(3, "utf"))
    strings = 8 + int.from_bytes(elements.bank[12:16], "big")
    for index in range(len(elements.rows)):
        key = strings + elements.value(index, "name")
        name = elements.bank[key:elements.bank.index(0, key)]
        if not name.endswith(b"/27_sys_worldmap_title_aif"):
            continue
        adx = CueTable(elements.blob(index, "data")).blob(0, "data")
        begin = int.from_bytes(adx[2:4], "big") + 4
        samples = int.from_bytes(adx[12:16], "big")
        size = ((samples+31)//32)*adx[5]*adx[7]
        if (data.count(adx)!=1 or adx[4:8]!=bytes((3,18,4,2))
                or adx[begin+size:begin+size+2]!=bytes.fromhex("8001")):
            raise ValueError("Unexpected title impact stream")
        # Silent ADX frames preserve the cue duration and all bank offsets.
        start = data.index(adx)+begin
        return data[:start] + bytes(size) + data[start+size:]
    raise ValueError("Missing title logo impact")


def build(source, destination):
    archive = bytearray(struct.pack("<4I", 0, 16, 20, 64))
    names = bytearray()
    for name, transform in ((SCENE, title_scene), (BANK, title_audio)):
        payload = transform((source/name).read_bytes())
        key = name.encode("ascii")
        start = len(archive)
        offset = (start+20+len(key)+1+63)//64*64 - start
        header = struct.pack("<5I", len(payload)+offset, len(payload), offset, 0, 0) + key
        archive.extend(header.ljust(offset, bytes(1)))
        archive.extend(payload)
        names.extend(bytes([len(key)]) + key)
    target = destination / "mods/DayStageArcade"
    target.mkdir(exist_ok=True, parents=True)
    (target / "+Title.ar.00").write_bytes(archive)
    (target / "+Title.arl").write_bytes(struct.pack("<4sII", b"ARL2", 1, len(archive)) + names)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    options = parser.parse_args()
    build(options.source, options.destination)
