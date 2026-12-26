"""Replay both TV footer hover targets without sending a click."""
import argparse
import json
from pathlib import Path
import subprocess
import sys

import numpy as np
from PIL import Image

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'tools/visual-diff'))
from compare import load, measure

# Whole 81 × 36 panel at the fixed native and tv-wide fixture origins.
reference = root / 'reference/measurements/player/tv/subtitles-hover.png'
origin = (1730, 947)


def check_disk(rest, hovered, start):
    # The center scanline crosses the entire 36 pt end cap. Compare against
    # rest to include the glyph, the outer edge and the gap between buttons.
    change = hovered.astype(int) - rest.astype(int)
    row = change[17, :, 0]
    span = np.flatnonzero(row >= 9)
    if (span[0], span[-1]) != (start, start + 35):
        raise AssertionError(f'Unexpected highlight at columns {span}')
    outside = np.r_[0:start, start+36:81]
    if np.any(change[:, outside]):
        raise AssertionError('Hover changed pixels outside its own end cap')
    if abs(int(row[start + 7]) - 18) > 1:
        raise AssertionError('Unexpected hover brightness')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('showcase', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--before', type=Path, help='Optional pre-fix tv-wide subtitle hover frame')
    args = parser.parse_args()
    args.output.mkdir(exist_ok=True, parents=True)
    native, _, info = load(reference)
    if native.shape != (190, 222, 3):
        raise ValueError('Expected the original 222 × 190 native crop')
    native = native[116:152, 106:187]

    def panel(path):
        frame, _, _ = load(path)
        if frame.shape != (1041, 1851, 3):
            raise ValueError('Expected tv-wide at 1×')
        x, y = origin
        return frame[y:y+36, x:x+81]

    def capture(name, *actions):
        target = args.output / (name + '.png')
        run = subprocess.run([args.showcase.resolve(), '--player-reference', 'tv-wide', *actions,
                              '--frames', '26', '--output', target],
                             check=True, capture_output=True, text=True, timeout=60)
        if 'VUID-' in run.stdout + run.stderr:
            raise RuntimeError(run.stdout + run.stderr)
        return panel(target)

    rest = capture('rest')
    subtitles = capture('subtitles', '--hover', 'Subtitles')
    audio = capture('audio', '--hover', 'Audio options')
    check_disk(rest, subtitles, 0)
    check_disk(rest, audio, 45)
    metrics, difference = measure(native, subtitles)
    report = dict(reference=info, native_origin=[106, 116], candidate_origin=origin,
                  status='validation pending', subtitles=metrics,
                  limitations=['Native build and scale unconfirmed', 'Panel-only comparison',
                               'Only the subtitle hover has a native reference'])
    samples = [native]
    if args.before:
        before = panel(args.before)
        report['before'], _ = measure(native, before)
        samples.append(before)
    samples.extend([subtitles, difference])
    Image.fromarray(np.concatenate(samples, axis=1)).save(args.output / 'comparison.png')
    (args.output / 'metrics.json').write_text(json.dumps(report, indent=2) + '\n')
    print('Subtitle hover SSIM', metrics['ssim'], 'MAE', metrics['mae'])


if __name__ == '__main__':
    main()
