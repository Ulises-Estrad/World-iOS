"""Cut the local retail SFDs on decoded frame numbers and keep the two voice mixes."""
from pathlib import Path
import subprocess
import tempfile
import argparse

# End frames are exclusive. Each loop uses the same 30000/1001 time base.
SCENES = {
    'Fleet': [('OPN', 0, 7561), ('OPN', 10032, 10893)],
    'Awakening': [('DGA', 0, 443), ('DGA', 510, 579), ('DGA', 911, 1357)],
    'Colossus': [('TGS', 0, 690), ('TGU', 128, 989)],
    'Perfect': [('DGB', 0, 1139), ('DGB', 1229, 1905)],
}
FPS = 30000 / 1001


def build(ff, movie_folder, output, scratch, name, cuts):
    def run(*args):
        subprocess.run([ff, '-hide_banner', '-loglevel', 'fatal', '-y', *args], check=True)

    sources = list(dict.fromkeys(k for k, _, _ in cuts))
    inputs = []
    for key in sources:
        sfd = next(movie_folder.glob('evmo_m*' + key + '_*.sfd'))
        inputs.extend(['-i', sfd])
        # Each SFD audio stream contains a 5.1 AIX container. The ADX pairs
        # carry fronts, surrounds, then centre/LFE. Keep the language split.
        streams = []
        for index in (0, 1):
            streams.extend(['-map', f'0:a:{index}', '-c', 'copy', '-f', 'data', scratch / f'{key}{index}.aix'])
        run('-i', sfd, *streams)

    seconds = sum(end - start for _, start, end in cuts) / FPS
    vf = []
    for i, (key, start, end) in enumerate(cuts):
        vf.append(f'[{sources.index(key)}:v:0]trim=start_frame={start}:end_frame={end},setpts=N*1001/30000/TB[v{i}]')
    stack = ''.join(f'[v{i}]' for i in range(len(cuts)))
    height = 432 if name == 'Fleet' else 576
    vf.append(f'{stack}concat=n={len(cuts)}:v=1:a=0,scale=1024:{height}:flags=lanczos,setsar=1,'
              f'setpts=N*1001/30000/TB,fade=in:d=0.16,fade=out:st={seconds-.28}:d=0.26[out]')
    run(*inputs, '-filter_complex', ';'.join(vf), '-map', '[out]', '-r', '30000/1001',
        '-c:v', 'mpeg1video', '-q:v', '3', '-g', '15', '-bf', '0', '-an', '-f', 'mpeg1video',
        output / f'{name}.m1v')
    for index, language in enumerate(('en', 'ja')):
        audio, filters = [], []
        for i, (key, start, end) in enumerate(cuts):
            audio.extend(['-i', scratch / f'{key}{index}.aix'])
            # Rebuild sample timestamps. The AIX demuxer timestamps include
            # ADX block headers and drift by 12.5% over the decoded samples.
            left = round(start * 48000 / FPS) - (3360 if i else 0)
            right = round(end * 48000 / FPS) + (3360 if i+1 < len(cuts) else 0)
            for ch in range(3):
                filters.append(f'[{i}:a:{ch}]asetpts=N/SR/TB,atrim=start_sample={left}:end_sample={right},'
                               f'asetpts=N/SR/TB,apad=whole_len={right-left},atrim=end_sample={right-left}[s{i}{ch}]')
            filters.append(f'[s{i}0][s{i}1][s{i}2]amerge=inputs=3,'
                           'pan=stereo|c0=0.66*c0+0.32*c2+0.48*c4+0.07*c5|'
                           f'c1=0.66*c1+0.32*c3+0.48*c4+0.07*c5[a{i}]')
        track = 'a0'
        for i in range(1, len(cuts)):
            filters.append(f'[{track}][a{i}]acrossfade=ns=6720:c1=qsin:c2=qsin[m{i}]')
            track = f'm{i}'
        filters.append(f'[{track}]afade=t=in:d=0.18,afade=t=out:st={seconds-.52}:d=0.49,'
                       'alimiter=limit=0.75:attack=5:release=120:level=false:latency=true[mix]')
        run(*audio, '-filter_complex', ';'.join(filters), '-map', '[mix]',
            '-ar', '48000', '-c:a', 'mp2', '-b:a', '224k', '-f', 'mp2', output / f'{name}.{language}.mp2')
    print(name, round(seconds, 3), flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('movie_folder', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--ffmpeg', default='ffmpeg')
    args = parser.parse_args()
    args.output.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory() as folder:
        for name, cuts in SCENES.items():
            build(args.ffmpeg, args.movie_folder, args.output, Path(folder), name, cuts)
