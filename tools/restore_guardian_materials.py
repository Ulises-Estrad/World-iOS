"""Restore Guardian texture layers in a Duel pack using extracted BossPetra DDS files."""
import argparse
import hashlib
import shutil
import struct
from pathlib import Path

from PIL import Image

# NGT1 stores the second trial with ho/ keys. The Duel loader remaps them to dg/.
SHEETS = (
    "kami_tra", "kami_spe", "em_ptra_glow_dif", "em_dark01_noise",
    "em_ptra_body01_dif", "em_ptra_body01_msk", "em_ptra_body01_env",
    "em_ptra_metal01_dif", "em_ptra_metal01_spc", "em_ptra_metal01_spe",
    "em_ptra_metal01_nml", "em_eday_sky_env", "em_ptra_metal02_dif",
    "em_ptra_metal02_spc", "em_ptra_metal02_spe", "em_ptra_metal01_env",
)


def table(stream):
    def number():
        return struct.unpack("<I", stream.read(4))[0]
    if stream.read(4) != b"NGT1":
        raise ValueError("Expected a Duel NGT1 pack")
    count = number()
    if not 0 < count <= 760:
        raise ValueError("Invalid texture count")
    entries = {}
    for _ in range(count):
        length = number()
        if not 0 < length <= 512:
            raise ValueError("Invalid texture key")
        name = stream.read(length).decode("ascii")
        w, h = number(), number()
        if name in entries or not 0 < max(w, h) <= 8192 or min(w, h) == 0:
            raise ValueError(name)
        entries[name] = (w, h, stream.tell())
        stream.seek(w * h * 4, 1)
    if "ho/em_ptra_body01_dif" not in entries:
        raise ValueError("Missing Guardian model textures")
    return entries


def restore(pack, boss, output):
    if pack.resolve() == output.resolve():
        raise ValueError("Choose a separate output file")
    maps = {}
    for name in SHEETS:
        with Image.open(boss / (name + ".dds")) as source:
            maps["ho/" + name] = (*source.size, source.convert("RGBA").tobytes())
    with pack.open("rb") as src:
        original = table(src)
        offset = src.tell()
        names = sorted(original.keys() | maps.keys())
        if len(names) > 760:
            raise ValueError("Too many textures")
        with output.open("xb") as dst:
            dst.write(struct.pack("<4sI", b"NGT1", len(names)))
            for name in names:
                if name in maps:
                    w, h, pixels = maps[name]
                else:
                    w, h, pos = original[name]
                    src.seek(pos)
                    pixels = src.read(w * h * 4)
                if len(pixels) != w * h * 4:
                    raise ValueError(name)
                dst.write(struct.pack("<I", len(name)) + name.encode("ascii"))
                dst.write(struct.pack("<II", w, h))
                dst.write(pixels)
            src.seek(offset)
            shutil.copyfileobj(src, dst, 1024 * 1024)
        with output.open("rb") as dst:
            actual = table(dst)
            src.seek(offset)
            if hashlib.file_digest(src, "sha256").digest() != hashlib.file_digest(dst, "sha256").digest():
                raise ValueError("Model, rig or audio data changed")
            for name, (w, h, data) in maps.items():
                width, height, pos = actual[name]
                dst.seek(pos)
                if (width, height) != (w, h) or dst.read(len(data)) != data:
                    raise ValueError("Texture verification failed for " + name)
    print(f"Verified {len(maps)} original sheets and unchanged model, rigs and audio")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("pack", "boss", "output"):
        parser.add_argument(key, type=Path)
    args = parser.parse_args()
    restore(args.pack, args.boss, args.output)
