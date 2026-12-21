"""Pack the selected Sparkle sheets and NightEnemyCommon noise from local game archives."""
from pathlib import Path
import argparse
import hashlib
import struct

# The string keys are also used by the common GPU bank. No game files are in source control.
SHEETS = {
    'EvilEnemyTitan': ('eff_em_titn_shockwave_ray00', 'eff_com_blur_belt01',
                       'eff_com_blur_belt02', 'eff_com_blur_belt03', 'eff_com_shockwave03'),
    'EvilEnemyBigMother': ('eff_com_liquid00','eff_com_liquid01','eff_common_ray01'),
    'EvilEnemyMaster': ('eff_com_ray_spiral00',),
    'EvilCommon': ('eff_common_hitshock00',),
    'EvilActionCommon': ('eff_common_darkfire_pa16_00','eff_common_smoke_pa16_00','eff_com_star00'),
    'BossPetra': ('em_dark01_noise','eff_common_enargy1','eff_boss_pet_start_sphere01'),
    'BossPhoenix': ('eff_boss_chn_wind1', 'eff_boss_chn_tornado2'),
    'BossEggDragoon': ('eff_boss_egb_drill_locus00',),
    'BossDarkGaia': ('eff_com_blur_belt05','eff_com_blur_belt06','eff_boss_dg_scratch_hit00'),
}


def pack(archives, target):
    from PIL import Image
    entries = []
    for archive, sheets in SHEETS.items():
        for key in sheets:
            source = archives[archive] / (key + '.dds')
            with Image.open(source) as im:
                if im.format != 'DDS' or not (1 <= im.width <= 512 and 1 <= im.height <= 512):
                    raise ValueError(f'Invalid effect image {source}')
                pixels = im.convert('RGBA').tobytes()
                name = ('source/' + key).encode('ascii')
                entries.append(struct.pack('<I',len(name)) + name + struct.pack('<II',*im.size) + pixels)
    body = struct.pack('<4sI',b'FXB1',len(entries)) + b''.join(entries)
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes(body)
    print(hashlib.sha256(body).hexdigest(), ' SoloGaia/BossEffects.bin')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('extracted', type=Path, help='Folder of original archive directories named in SHEETS')
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    pack({k: args.extracted / k for k in SHEETS}, args.output)
