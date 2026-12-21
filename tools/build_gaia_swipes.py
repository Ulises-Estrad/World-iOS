"""Build the Perfect Dark Gaia Colossus swipes from the local BossFinalDarkGaia files.

Convert the named HKX clips next to their originals using em_boss_las2_body.skl.hkx
at 30 fps with Y up, +Z forward, right handed, meters and no helper bones.
"""

import argparse
import struct
from pathlib import Path

import numpy as np

from build_phoenix import geometry, motion, skeleton


# Exact source key counts, including the shared first and last idle pose.
CLIPS = (("las2_battle_b01", 121), ("las2_battle_b02", 121), ("las2_battle_a03", 97))


def build(folder, output):
    rig = skeleton(folder / "em_boss_las2_body.model")
    names, parents, _ = rig
    if len(names) != 243 or names[0] != "em_boss_las2_body":
        raise ValueError("Unexpected final boss skeleton")
    for side in ("L", "R"):
        wrist = names.index("Wrist_" + side)
        if names[wrist + 12] != "Middle4_" + side or parents[wrist] != wrist - 1:
            raise ValueError("Unexpected claw hierarchy")
    # The terminal phalanges stop at the base of the nail. Measure the
    # actual end of each fully weighted talon in its local bind space.
    vertices = {names.index("Wrist_" + side) + offset: []
                for side in ("L", "R") for offset in (4, 8, 12, 16, 20)}
    for _, _, positions, _, _, joints, weights, *_ in geometry(folder / "em_boss_las2_body.model"):
        for bone, parts in vertices.items():
            mask = ((joints == bone) & (weights == 255)).any(axis=1)
            if mask.any():
                parts.append(positions[mask])
    tips = []
    for bone, parts in vertices.items():
        inverse = rig[2][bone]
        local = np.concatenate(parts) @ inverse[:3, :3].T + inverse[:3, 3]
        tip = local[np.argmax(np.linalg.norm(local, axis=1))]
        if not 45.0 < tip[0] < 59.0 or not np.isfinite(tip).all():
            raise ValueError(f"Invalid tip for {names[bone]}")
        tips.append(tip)
    # Match HKX annotation order to the model skeleton, including the
    # interleaved cape, hair and internal driver nodes.
    data = bytearray(struct.pack("<4sI", b"SWP2", len(names)))
    data.extend(np.asarray(tips, dtype="<f4").tobytes())
    for name, frames in CLIPS:
        keys = motion(folder / (name + ".anm.glb"), rig, minion=True)
        if keys.shape != (frames, len(names), 10) or not np.isfinite(keys).all():
            raise ValueError(f"Unexpected keys in {name}")
        data.extend(keys.astype("<f4").tobytes())
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(data)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("output", type=Path)
    options = parser.parse_args()
    build(options.folder, options.output)
