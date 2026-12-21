"""Pack the two optional flight trials from the owner's extracted night stages.

Convert each enemy's clips, Titan's weapon tracks and Snow's Root_aurora clips to .anm.glb
beside the source HKX using each model's own skeleton as in build_phoenix.
"""
from collections import defaultdict
from pathlib import Path
import argparse
import struct

import numpy as np
from PIL import Image
from scipy.spatial.transform import Rotation

from build_phoenix import decode, geometry, lightmaps, motion, skeleton, sounds, terrain, texture


# Mykonos windmills and the large DrifticeG floe off the Holoska coast.
COURTS = [
    ("ap", "Mykonos", "Titan", "titn", [336.06, 22.33, 131.97], [3.3, 2.1, 3.3]),
    ("ho", "Snow", "BigMother", "recb", [-1.5, .08, 34.0], [2.1, 1.62, 2.1]),
]

# The spire on the left edge of the floe crosses the opening dolly.
# Its snow cap is a separate instance, 4.47 units above the trial floor.
COAST_SPIRE = ("iceBlockE02_@041", "iceBlockF04_@051", "iceBlockF04_@052",
               "iceBlockG06_@005", "iceBlockP00_@009")


def aurora_curve(model, pos, joints, weights):
    """Project the skinned loop onto its fundamental to keep the sky in one static batch."""
    rig = skeleton(model)
    clip = motion(model.with_suffix(".anm.glb"), rig, minion=True)[:-1]
    local = np.tile(np.eye(4), (len(clip), len(rig[0]), 1, 1))
    rotation = Rotation.from_quat(clip[:, :, 3:7].reshape(-1, 4)).as_matrix()
    local[:, :, :3, :3] = rotation.reshape(len(clip), -1, 3, 3) * clip[:, :, None, 7:]
    local[:, :, :3, 3] = clip[:, :, :3]
    for child, parent in enumerate(rig[1]):
        if parent >= 0:
            local[:, child] = local[:, parent] @ local[:, child]
    skin = (local @ rig[2])[:, joints]
    weighted = np.sum(skin * weights[None, :, :, None, None], axis=2) / 255
    frames = np.einsum("tnij,nj->tni", weighted, np.c_[pos, np.ones(len(pos))])[:, :, :3]
    # Fit the stage's five long sky curtains above the lower coastal horizon.
    frames = (frames * [.104, .064, .104]) @ Rotation.from_euler("y", 3.5).as_matrix().T
    curve = np.fft.rfft(frames, axis=0) / len(frames)
    return curve[0].real, 2 * curve[1].real, -2 * curve[1].imag


def night_music(out, windmill, cool_edge):
    """Append two stereo loops. Decode once at build time, never in the game mixer."""
    import subprocess
    from imageio_ffmpeg import get_ffmpeg_exe

    out.write(b"MUS1")
    for path, gain in ((windmill, .71), (cool_edge, .63)):
        raw = subprocess.check_output([get_ffmpeg_exe(), "-v", "error", "-nostdin", "-i", str(path),
                                       "-ar", "48000", "-ac", "2", "-f", "f32le", "-"])
        x = np.frombuffer(raw, dtype="<f4").reshape(-1, 2)
        audible = np.flatnonzero(np.max(np.abs(x), axis=1) > .008)
        if not len(audible) or not np.isfinite(x).all():
            raise ValueError(f"No usable audio in {path}")
        # Keep the attack transient and overlap the decaying final chord with
        # the opening pickup. Both inputs have several seconds of trailing silence.
        y = x[max(0, audible[0] - 960):audible[-1] + 2400].copy()
        if not 96000 <= len(y) <= 16000000:
            raise ValueError(f"Unsupported song duration for {path}")
        overlap = 24000
        fade = np.linspace(0, 1, overlap, dtype=np.float32)[:, None]
        y[:480] *= np.linspace(0, 1, 480, dtype=np.float32)[:, None]
        y[:overlap] += y[-overlap:] * (1 - fade) ** 2
        y = y[:-overlap] * gain
        if np.max(np.abs(y)) >= 1:
            raise ValueError(f"Reduce the music gain for {path}")
        out.write(struct.pack("<I", len(y)))
        out.write(np.rint(y * 32767).astype("<i2").tobytes())


def night_effects(out, root):
    """Boss-local arrival and roar sounds from the matching native banks."""
    names = {
        "Titan": {
            "jumpfall": "fall", "jumpimpact": "land", "angry": "roar",
            "attack_verimpact_ready": "charge", "attack_ver_swing": "swing",
            "attack_verimpact_hit": "slam", "shockwave_fire": "wave",
            "attack_verimpact_move": "travel", "attack_hor_swing": "spin",
            "continuation_swing1": "wind1", "continuation_swing2": "wind2",
            "cont_swing3": "wind3", "continuation_hit1": "hit", "cont_hit3": "hit3",
            "damage_big": "stagger",
        },
        "BigMother": {
            "randing": "land", "found": "roar", "sign_attack": "windup",
            "punch_vertical": "punch", "turning_punch": "sweep", "damage_strong": "stagger",
        },
    }
    impacts = [
        ("game/SuperSonic/se_player_sonic.csb", "sn_land_waterdeep", "splash"),
        ("EvilActionCommon_Snow/se_object_snw_evil.csb", "objsn_snw_icebreak", "crack"),
    ]
    out.write(b"SFX1" + struct.pack("<I", sum(map(len, names.values())) + len(impacts)))
    for bank, source, label in impacts:
        sub = next(data for key, data in sounds(root / bank) if key.endswith("_" + source + "_aif"))
        cue = ("trial/" + label).encode()
        pcm = decode(sub, 0)
        out.write(struct.pack("<I", len(cue)) + cue + struct.pack("<I", len(pcm) // 2) + pcm)
    for boss, choices in names.items():
        bank = root / ("EvilEnemy" + boss) / ("se_enemy_" + boss.lower() + "_evil.csb")
        waves = {name[3:-4]: sub for name, sub in sounds(bank)}
        prefix = "enmes_titn_" if boss == "Titan" else "enmes_bigm_"
        for source, tag in choices.items():
            cue = ("trial/" + boss + "/" + tag).encode()
            pcm = decode(waves[prefix + source], 0)
            out.write(struct.pack("<I", len(cue)) + cue)
            out.write(struct.pack("<I", len(pcm) // 2) + pcm)


def club_tracks(boss):
    """Convert the three-joint weapon files into a track local to Hand_R."""
    rig = (["em_dark_titnb_hi", "Reference", "titnb"], [-1, 0, 1], np.tile(np.eye(4), (3, 1, 1)))
    neutral = motion(boss / "titn_weapon.anm.glb", rig, minion=True)[0, 2]
    # Match the socket in the right palm used by the review clips.
    grip = Rotation.from_quat(neutral[3:7]).inv() * Rotation.from_rotvec([-.072, 0, -.145])

    def attach(poses, name):
        if name == "shockwave_l":
            name = "shockwave"  # The side variant shares the overhead weapon track.
        if name in ("atk_roll", "atk_triple", "shockwave", "shockwave_jump_s", "shockwave_jump", "shockwave_jump_e"):
            raw = motion(boss / f"titn_{name}_w.anm.glb", rig, minion=True)[:, 2]
            # The spin and club have different sample counts. Resample the
            # socket rotation as well as its position at the body keys.
            t = np.linspace(0, len(raw) - 1, len(poses))
            a = raw[t.astype(int)]
            b = raw[np.ceil(t).astype(int)].copy()
            b[np.sum(a[:, 3:7] * b[:, 3:7], axis=1) < 0, 3:7] *= -1
            track = a + (b - a) * (t % 1)[:, None]
        else:
            track = np.tile(neutral, (len(poses), 1))
        track[:, 3:7] = (Rotation.from_quat(track[:, 3:7]) * grip).as_quat()
        track[:, 7:] = 1
        return np.concatenate((poses, track[:, None, :]), axis=1)
    return attach


def night_finish(boss, key, rig):
    """Join the four successful enemy tracks, dropping duplicate boundary keys."""
    actions = ("01_f" if key == "titn" else "01", "02", "03", "04")
    tracks = [motion(boss / f"{key}_atk_chanse{part}.anm.glb", rig, minion=True) for part in actions]
    # Contact keys are expressed in the source 30 Hz timeline.
    expected = [21, 30, 34, 78] if key == "titn" else [56, 27, 37, 154]
    if list(map(len, tracks)) != expected:
        raise ValueError("Check the sample rate for " + key)
    return np.concatenate([clip[:-1] for clip in tracks[:-1]] + tracks[-1:])


def build(root, dest, windmill=None, cool_edge=None):
    textures = {}
    batches = defaultdict(list)
    rigs = []
    for code, country, actor, key, center, scale in COURTS:
        boss = root / ("EvilEnemy" + actor)
        stage = root / ("ActN_" + country + "Evil")
        folders = [root / ("Cmn" + country), root / ("EvilActionCommon_" + country),
                   root / ("CmnActN_Terrain_" + country), stage, boss]
        materials = {f.stem: texture(p, f.stem) for p in folders for f in p.glob("*.texset")}
        dds = {f.stem: f for p in folders for f in p.glob("*.dds")}
        maps = lightmaps(stage)
        model = boss / ("em_dark_" + key + "_hi.model")
        rig = skeleton(model)
        if key == "titn":
            # Titan's Havok reference skeleton rolls the right leg and
            # shoulder plate by 180 degrees about the local bone axis
            # relative to the mesh bind frame. Change only the skin basis.
            # The animation and the parent-child joint offsets stay intact.
            names, parents, inv = rig
            inv = inv.copy()
            for joint in ("Thigh_R", "hiza_R", "Calf_R", "Foot_R", "Toe_R", "senaka_R"):
                inv[names.index(joint), 1:3, :] *= -1
            rig = names, parents, inv
        rigs.append((boss, key, rig))
        prefix = code + "/"
        coast = country == "Snow"
        radius = 210 if coast else 110
        arch = Rotation.from_euler("y", 2.16).as_matrix().T
        # Bake the authored nearby point lights once. Their radii and
        # attenuation are in the unscaled level's coordinate system.
        lamps = []
        for f in sorted((root / ("#" + stage.name)).glob("*.light")):
            source = f.read_bytes()
            if len(source) >= 72 and source[24:28] == b"\0\0\0\1":
                data = np.frombuffer(source, ">f4", 11, 28).astype("f")
                if data[10] > 0 and np.linalg.norm(data[:3] - center) < radius + data[10]:
                    lamps.append(data)
        if not lamps:
            raise ValueError("Missing night stage lights")


        def register(name, limit):
            if not name:
                return ""
            full = prefix + name
            textures[full] = (dds[name], limit)
            return full

        def insert(group, src, matrix=None, instance=""):
            parts = list(geometry(src))
            if group.startswith("berg/"):
                # Share one pivot between the ice wall, cap and edge.
                points = np.vstack([part[2] for part in parts])
                lo, hi = points.min(0), points.max(0)
                origin = (lo + hi) * .5
                origin[1] = lo[1] + (hi[1]-lo[1]) * .29
                fit = 7.4 / max(hi[0]-lo[0], hi[2]-lo[2])
            for mat, slot, pos, normal, uv, joints, weights, ib, light in parts:
                if coast and mat == "snw_obj_soc_penguin":
                    continue
                gi = ""
                if matrix is not None:
                    pos = pos @ matrix[:3, :3].T + matrix[:3, 3] - center
                    distance = np.maximum(np.maximum(pos.min(0), -pos.max(0)), 0)
                    # Sail 05 is on the hill beyond the original static radius.
                    if np.linalg.norm(distance) > radius and "windmill_Ns02" not in src.stem:
                        continue
                    # Static sets need no bone indices. Store RGB in the
                    # otherwise empty bytes of the shared vertex format.
                    lighting_normal = normal @ np.linalg.inv(matrix[:3,:3]) / scale
                    lighting_normal /= np.maximum(1e-6, np.linalg.norm(lighting_normal, axis=1, keepdims=True))
                    light_sum = np.zeros_like(pos)
                    for lamp in lamps:
                        delta = lamp[:3] - center - pos
                        distance = np.maximum(1.e-5, np.linalg.norm(delta, axis=1))
                        if distance.min() > lamp[10]:
                            continue
                        w = np.clip((lamp[10] - distance) / max(.01, lamp[10] - lamp[9]), 0, 1)
                        # Limit point lights to the facing side, especially on thin walls.
                        facing = np.sum(lighting_normal * delta,axis=1) / distance
                        light_sum += (w*w*(3-2*w)*np.maximum(0.,facing))[:,None] * lamp[3:6]
                    joints[:, :3] = np.clip(np.rint(light_sum * 127), 0, 255).astype("u1")
                    pos *= scale
                    normal = lighting_normal
                    if coast:
                        pos, normal = pos @ arch, normal @ arch
                    for level in range(3):
                        record = maps.get(instance + "-level" + str(level))
                        if record:
                            atlas, size, offset = record
                            gi = atlas.parent.name + "_" + atlas.stem
                            dds[gi] = atlas
                            light = light * size + offset
                            break
                elif group.startswith("berg/"):
                    pos = (pos - origin) * fit
                    joints[:] = 0
                    weights[:] = 0
                elif group.startswith("break/"):
                    # Rigid prop and fracture keys share the original model pivot.
                    # The iceberg pivot is on its snow cap, above the water.
                    joints[:] = 0
                    weights[:] = 0
                    if coast:
                        pos *= [.64, .38, .64]
                        normal /= [.64, .38, .64]
                        normal /= np.maximum(1e-6, np.linalg.norm(normal, axis=1, keepdims=True))
                elif group == "boss":
                    if joints.max() >= len(rig[0]):
                        raise ValueError("Unbound night rig joint")
                elif mat == "evil_snw_dml_aurora":
                    # Interpolate the original facing across the folds. The
                    # camera-relative sky has no lightmap and no parallax.
                    ray = pos / np.linalg.norm(pos, axis=1, keepdims=True)
                    light = np.column_stack([(ray * normal).sum(1), ray[:, 1]])
                    pos, normal, sine = aurora_curve(src, pos, joints, weights)
                    # Sky vertices have no lamps or shading normals. The vertex
                    # shader recovers the two motion vectors from these channels.
                    if np.max(np.abs(sine)) > 16:
                        raise ValueError("Aurora displacement exceeds the packed range")
                    joints[:, :3] = np.rint(127 + sine * (127 / 16)).astype("u1")
                else:
                    pos *= .65
                    if coast:
                        pos = pos @ Rotation.from_euler("y", -1.07).as_matrix().T
                if mat == 'evil_snw_sky_under':  # Untextured underside below the ice
                    continue
                layers = materials[mat]
                diffuse = layers.get("diffuse", "")
                if diffuse not in dds:
                    raise ValueError((src, mat, layers))
                glow = layers.get("displacement", "")
                if not glow.endswith(("_lmi", "_ems", "_emi")) or glow not in dds:
                    glow = ""
                detail = ""
                if coast and group == "arena":
                    if mat == "evil_snw_water_basic":
                        gi, detail = layers["reflection"], layers["normal"]
                    elif mat.startswith("kt_snow_ground"):
                        detail = layers.get("normal", "")
                if group == "boss":
                    # The minions use a sphere-map material. Black in the
                    # colour texture is the reflective hide, not a shadow.
                    gi = "em_" + key + "_body01_env"
                    glow = diffuse.replace("_dif", "_msk")
                batch = (prefix + group, register(diffuse, 512 if group == "arena" else 1024),
                         register(detail, 512), register(glow, 512), register(gi, 256), slot)
                data = np.column_stack([pos, normal, uv, light]).astype("<f4").view("u1")
                batches[batch].append((np.column_stack([data, joints, weights]), ib))

        insert("boss", model)
        props = root / ("EvilActionCommon_" + country)
        if coast:
            keys = [0, 2, 3, 4, 5, 6, 9]
            for i, suffix in enumerate(keys):
                insert("break/ice" + str(i), props / f"evl_snw_obj_ky_iceberg_brk_{suffix:03}.model")
        if key == "titn":
            weapon, = geometry(boss / "em_dark_titnb_hi.model")
            _, slot, pos, normal, uv, joints, weights, ib, light = weapon
            joints = np.full_like(joints, len(rig[0]))
            weights = np.zeros_like(weights)
            weights[:, 0] = 255
            vertices = np.column_stack([pos, normal, uv, light]).astype("<f4").view("u1")
            club = ("ap/weapon", register("em_dark_titnb_hi", 512),
                    register("em_dark_titnb_hi_nrm", 512), "", "", 0)
            batches[club].append((np.column_stack([vertices, joints, weights]), ib))
            register("eff_em_titn_weapon_light00", 512)
        if not coast:
            # Four rigid rotors in the Mykonos night scene. Export around
            # their own pivots, preserving the sail cutouts and rope UVs.
            sails=stage / "root_5per.model"
            names,_,inverse=skeleton(sails)
            pivots=np.linalg.inv(inverse)[:, :3, 3]
            assert len(names)==5
            for material,slot,pos,normal,uv,joints,weights,ib,light in geometry(sails):
                assert np.all(weights[:,0]==255)
                texture_name=register(materials[material]["diffuse"],512)
                tri=ib.reshape(-1,3)
                bone=joints[tri,0]
                assert np.all(bone==bone[:,:1])
                for rotor in range(1,5):
                    verts,idx=np.unique(tri[bone[:,0]==rotor].ravel(),return_inverse=True)
                    xyz=pos[verts]-pivots[rotor]
                    data=np.column_stack([xyz,normal[verts],uv[verts],light[verts]]).astype("<f4").view("u1")
                    batch=(prefix+"sail"+str(rotor),texture_name,"","","",slot)
                    batches[batch].append((np.column_stack([data,joints[verts],weights[verts]]),idx.ravel()))
        insert("sky", next(stage.glob("*sky*.model")))
        if coast:
            curtains = sorted(stage.glob("Root_aurora*.model"))
            if len(curtains) != 5:
                raise ValueError("Expected the five Snow aurora models")
            for curtain in curtains:
                insert("sky", curtain)
        # Smaller versions of the actual coastal formations. Pick the
        # same indexed instances even if the extractor order changes.
        formations = ("icebergS_@01", "icebergQ_000", "icebergT_000", "iceberg_X_000")
        placed = set()
        for mesh, matrix, name in terrain(stage):
            if coast and "iceberg" in mesh.name:
                for kind, label in enumerate(formations):
                    if kind not in placed and mesh.stem.endswith(label):
                        insert("berg/" + str(kind), mesh)
                        placed.add(kind)
            if coast and name.endswith(COAST_SPIRE):
                continue
            insert("arena", mesh, matrix, name)
        if coast and len(placed) != len(formations):
            raise ValueError("Missing offshore Holoska ice meshes")

    def parts():
        for key, segments in batches.items():
            base, vertices, indices = 0, [], []
            for v, i in segments:
                if base + len(v) > 65535:
                    yield key, b"".join(vertices), b"".join(indices)
                    base, vertices, indices = 0, [], []
                vertices.append(v.tobytes())
                indices.append((i + base).astype("<u2").tobytes())
                base += len(v)
            yield key, b"".join(vertices), b"".join(indices)

    with dest.with_suffix(".partial").open("wb") as out:
        def write(*numbers):
            out.write(struct.pack("<" + "I" * len(numbers), *numbers))

        def string(s):
            write(len(s.encode()))
            out.write(s.encode())

        out.write(b"NGT1")
        write(len(textures))
        for name, (path, limit) in sorted(textures.items()):
            with Image.open(path) as source:
                im = source.convert("RGBA")
            im.thumbnail((limit, limit), Image.Resampling.LANCZOS)
            string(name)
            write(*im.size)
            out.write(im.tobytes())
        print("Textures", len(textures), out.tell())
        packed = list(parts())
        write(len(packed))
        for group, v, i in packed:
            for name in group[:-1]:
                string(name)
            write(group[-1], len(v) // 48, len(i) // 2)
            out.write(v)
            out.write(i)
        print("Batches", len(packed), out.tell())
        for boss, key, rig in rigs:
            names, parents, inv = rig
            armed = key == "titn"
            attach = club_tracks(boss) if armed else None
            write(len(names) + int(armed))
            for j, (name, parent) in enumerate(zip(names, parents)):
                assert parent < j
                string(name)
                write(parent + 1)
            if armed:
                string("Club")
                write(names.index("Hand_R") + 1)
                inv = np.concatenate((inv, np.eye(4)[None, :, :]))
            out.write(inv.astype("<f4").tobytes())
            clips = dict(intro="appear01", land="appear02", guard="kamae_l", dazed="piyori", flinch="damage_front",
                         roar="excite", rise="revival", strike="atk_triple", sweep="shockwave_s shockwave", defeated="dead")
            if armed:
                clips["spin"] = "atk_roll"
                clips["sideWave"] = "shockwave_s shockwave_l"
                clips["jumpWave"] = "shockwave_jump_s shockwave_jump shockwave_jump_e"
            else:
                clips.update(strike="atk_punch", sweep="atk_punch_roll", defeated="damage_dead",
                             jump="jump_s jump_l jump_e")
            clips["finish"] = None
            write(len(clips))
            for label, action in clips.items():
                if label == "finish":
                    clip = night_finish(boss, key, rig)
                    if armed:
                        clip = attach(clip, None)
                else:
                    segments = []
                    for name in action.split():
                        q = motion(boss / f"{key}_{name}.anm.glb", rig, minion=True)
                        segments.append(attach(q, name) if armed else q)
                    clip = np.concatenate(segments)
                if not armed and label in ("strike", "sweep", "jump"):
                    if len(clip) != {"strike": 101, "sweep": 111, "jump": 75}[label]:
                        raise ValueError("Unexpected Big Mother duration: " + label)
                if armed and label in ("strike", "sweep", "spin"):
                    # Combat markers in Fight are based on these source keys.
                    expected = {"strike": 174, "sweep": 97, "spin": 71}
                    if len(clip) != expected[label]:
                        raise ValueError("Unexpected Titan duration: " + label)
                assert np.isfinite(clip).all()
                string(label)
                write(len(clip))
                out.write(clip.astype("<f4").tobytes())
            print(key, out.tell())
        night_effects(out, root)
        if windmill is not None and cool_edge is not None:
            night_music(out, windmill, cool_edge)
    dest.with_suffix(".partial").replace(dest)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("destination", type=Path)
    parser.add_argument("--windmill", type=Path, help="Apotos / Titan battle remix")
    parser.add_argument("--cool-edge", type=Path, help="Holoska / Big Mother battle music")
    args = parser.parse_args()
    if bool(args.windmill) != bool(args.cool_edge):
        parser.error("Provide both night battle tracks together")
    build(args.root, args.destination, args.windmill, args.cool_edge)
