"""Reuse the in-game BC1 encoder and reserved map slots for the night trials."""
import argparse
import struct
import subprocess
import tempfile
from pathlib import Path

from build_boss_previews import install_tile


def build(opt):
    base = Path("mods/DayStageArcade/+WorldMap")
    archive = bytearray((opt.windows / base.with_suffix(".ar.00")).read_bytes())
    index = (opt.windows / base.with_suffix(".arl")).read_bytes()
    if index[:12] != struct.pack("<4sII", b"ARL2", 1, len(archive)):
        raise ValueError("Expected a single-part WorldMap mod")
    names = bytearray(index[12:])
    if names.lower().count(b"mat_stage_ss_011.dds") != 1 or b"mat_stage_ss_051.dds" in names.lower():
        raise ValueError("Expected the combined Phoenix and Dragoon data")
    folder = opt.output / "SoloGaia"
    folder.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as td:
        work = Path(td)
        stages = [("Titan", "011", opt.titan, opt.titan_frame),
                                         ("Mother", "051", opt.mother, opt.mother_frame)]
        if getattr(opt, "master", None) or getattr(opt, "guardian", None):
            if None in (opt.master, opt.guardian, opt.master_frame, opt.guardian_frame):
                raise ValueError("Both city captures and frame indices are required")
            stages.extend([("Master", "081", opt.master, opt.master_frame),
                           ("Guardian", "061", opt.guardian, opt.guardian_frame)])
        for boss, slot, video, frame in stages:
            for size, scale in (("l", "scale=924:520:flags=lanczos"),
                                ("s", "scale=268:135:flags=lanczos,format=rgba,pad=272:136:0:0:black")):
                subprocess.run([opt.ffmpeg, "-v", "error", "-y", "-ss", str(frame / 60), "-i", video,
                                "-frames:v", "1", "-vf", "crop=ih*16/9:ih," + scale, "-pix_fmt", "rgba",
                                "-f", "rawvideo", work / size], check=True)
            subprocess.run([opt.encoder, work / "l", folder / (boss + "Loading.dds"),
                            work / "s", work / "tile"], check=True)
            tile = (work / "tile").read_bytes()
            filename = f"mat_stage_ss_{slot}.dds"
            key = filename.encode("ascii")
            if slot == "011":
                # Apotos already has an Act 5 override. Keep its other eight cells.
                entry = archive.lower().index(key) - 20
                _, size, offset = struct.unpack_from("<3I", archive, entry)
                p = entry + offset
                if archive[p+84:p+88] != b"DXT5" or struct.unpack_from("<II",archive,p+12) != (512,1024):
                    raise ValueError("Expected the Act 5 BC3 atlas")
                # BC3 has an eight-byte alpha block before each BC1 colour
                # block. Replace only complete colour cells in every mip.
                offset = p + 128
                for level in range(struct.unpack_from("<I", archive, p+28)[0]):
                    scale = 1 << level
                    pitch, rows = max(1,256//scale), max(1,128//scale)
                    for y in range((68+scale-1)//scale, 102//scale):
                        for x in range((135+scale-1)//scale, 203//scale):
                            u = min(67,max(0,x*scale-136+scale//2))
                            v = min(33,y*scale-68+scale//2)
                            position = offset + 16*(y*pitch+x)
                            if position+16 > p+size:
                                raise ValueError("Truncated BC3 mip")
                            start = 8*(v*68+u)
                            # Never resize the archive. All later atlas entries
                            # are addressed by walking the original record sizes.
                            struct.pack_into("<H6x8s", archive, position, 0xffff, tile[start:start+8])
                    offset += 16*pitch*rows
                if len(archive) != struct.unpack_from("<I", index, 8)[0]:
                    raise ValueError("Preview update changed the size of the WorldMap archive")
            else:
                data = install_tile((opt.textures / filename).read_bytes(), tile)
                offset = ((len(archive) + 21 + len(key) + 63) // 64 * 64) - len(archive)
                head = struct.pack("<5I", len(data) + offset, len(data), offset, 0, 0) + key + b"\0"
                archive += head.ljust(offset, b"\0") + data
                names += bytes([len(key)]) + key
    (opt.output / base.parent).mkdir(parents=True, exist_ok=True)
    (opt.output / base.with_suffix(".ar.00")).write_bytes(archive)
    (opt.output / base.with_suffix(".arl")).write_bytes(struct.pack("<4sII", b"ARL2", 1, len(archive)) + names)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("windows", "textures", "encoder", "titan", "mother", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--ffmpeg", default="ffmpeg")
    parser.add_argument("--titan-frame", type=int, required=True)
    parser.add_argument("--mother-frame", type=int, required=True)
    for name in ("master", "guardian"):
        parser.add_argument("--" + name, type=Path)
        parser.add_argument("--" + name + "-frame", type=int)
    build(parser.parse_args())
