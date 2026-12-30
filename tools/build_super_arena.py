"""Build the small player stage used by the six standalone Super Sonic missions.

Pass the unpacked #BossFinalDarkGaia.ar.00 and BossFinalDarkGaia.ar.00
through .03 in order. The destination must be a new directory.
"""
import argparse
from pathlib import Path
import re
import struct
import xml.etree.ElementTree as ET


def entries(path):
    data = path.read_bytes()
    if struct.unpack_from("<3I", data) != (0, 16, 20):
        raise ValueError(f"Unpack {path} before building the stage")
    pos = 16
    while pos < len(data):
        step, size, offset = struct.unpack_from("<3I", data, pos)
        if offset <= 20 or offset + size > step or pos + step > len(data):
            raise ValueError(f"Invalid entry at {pos} in {path}")
        name = data[pos + 20:data.index(0, pos + 20, pos + offset)].decode("ascii")
        yield name, data[pos + offset:pos + offset + size]
        pos += step


def archive(folder, name, items):
    data = bytearray(struct.pack("<4I", 0, 16, 20, 64))
    names = bytearray()
    for key, value in items.items():
        title = key.encode("ascii")
        names.extend(bytes([len(title)]) + title)
        offset = 21 + len(title)
        offset += (-(len(data) + offset)) % 64
        data.extend(struct.pack("<5I", offset + len(value), len(value), offset, 0, 0))
        data.extend(title.ljust(offset - 20, b"\0"))
        data.extend(value)
    (folder / (name + ".ar.00")).write_bytes(data)
    (folder / (name + ".arl")).write_bytes(b"ARL2" + struct.pack("<II", 1, len(data)) + names)


def build(folder, header, parts):
    source = dict(entries(header))
    settings = {"Stage.stg.xml", "SceneEffect.prm.xml", "ObjectCulling.prm.xml",
                "Terrain.prm.xml", "Boss.prm.xml"}
    stage = {k: v for k, v in source.items() if k in settings or k.endswith((".light", ".light-list"))}
    layer, end, _ = source["Set.set.xml"].partition(b"</LayerDefine>")
    if not end or not settings.issubset(stage):
        raise ValueError("Missing stage settings")
    stage["Set.set.xml"] = layer + end + b"\n</SetObject>\n"
    stage["StageObject.sto.xml"] = b'<?xml version="1.0" encoding="utf-8" standalone="no"?><StageObject/>'
    stage["Stage.stg.xml"] = re.sub(b"<Terrain>.*?</Terrain>", b"", stage["Stage.stg.xml"], flags=re.S)
    tree = ET.fromstring(stage["Stage.stg.xml"])
    if tree.find("SuperSonic") is None or tree.find(".//Terrain") is not None:
        raise ValueError("Wrong player or terrain settings")
    ET.fromstring(stage["Set.set.xml"])
    common = {}
    for part in parts:
        for key, value in entries(part):
            if key.endswith(".model"):
                continue
            if key.startswith(("ui_", "mat_", "sp_sonic", "eff_com", "eff_obj")) or key in ("Autodraw.txt", "light-field.lft"):
                common[key] = value
    if not common or any("gaia" in name.lower() or name.endswith(".hkx") for name in common):
        raise ValueError("Unexpected common resources")
    folder.mkdir(parents=True)
    archive(folder, "#BossEggDragoon", stage)
    archive(folder, "BossEggDragoon", common)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("folder", type=Path)
    cli.add_argument("header", type=Path)
    cli.add_argument("parts", nargs=4, type=Path)
    build(**vars(cli.parse_args()))
