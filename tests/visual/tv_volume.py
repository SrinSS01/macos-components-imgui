"""Replay the Apple TV volume crop at a fixed origin on the black TV fixture."""
import argparse
import json
from pathlib import Path
import subprocess
import sys

from PIL import Image

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'tools' / 'visual-diff'))
from compare import compare, load

reference = root / 'reference/measurements/player/tv/volume.png'
# Fixture panel starts at (667, 32). The reference begins six pixels inside
# its left edge and fifteen pixels above its top. Never fit this to output.
origin = (673, 17)
size = (106, 58)


def check(full, output):
    native, metadata, info = load(reference)
    if info['sha256'] != metadata['sha256']:
        raise ValueError('Unrecognized reference PNG')
    frame, _, _ = load(full)
    if frame.shape != (480, 856, 3):
        raise ValueError('Expected 856 × 480 at 1×')
    x, y = origin
    w, h = size
    region = frame[y:y+h, x:x+w]
    candidate = output / 'volume-vulkan.png'
    Image.fromarray(region).save(candidate)
    fields = dict(component='slider', state='volume maximum', scale=1, width=w, height=h,
                  colorSpace='sRGB', background='black', source=full.name, origin=origin)
    candidate.with_suffix('.json').write_text(json.dumps(fields, indent=2) + '\n')
    metrics = compare(reference, candidate, output)
    print('Volume crop only:', metrics['status'], 'SSIM', metrics['ssim'],
          'MAE', metrics['mae'], 'changed', metrics['changed_pixels'],
          'max edge error', metrics['edge_max_px'])
    # Diagnostic probes detect layout and color regressions independently of
    # the fidelity gates. Native capture conditions remain unverified.
    probes = [(48, 14, 1), (48, 15, 4), (48, 22, 3), (48, 48, 4), (48, 49, 1),
              (48, 29, 3), (48, 30, 4), (48, 33, 4), (48, 34, 3),
              (99, 28, 4), (99, 31, 4), (99, 34, 4), (92, 28, 3)]
    for x, y, tolerance in probes:
        error = abs(region[y, x].astype(int) - native[y, x]).max()
        if error > tolerance:
            raise AssertionError(f'({x},{y}) got {region[y,x]}, expected {native[y,x]} ±{tolerance}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('showcase', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    full = args.output / 'tv.png'
    run = subprocess.run([str(args.showcase.resolve()), '--player-reference', 'tv',
                          '--output', str(full)], check=True, capture_output=True,
                         text=True, timeout=45)
    if 'VUID-' in run.stdout + run.stderr:
        raise RuntimeError(run.stdout + run.stderr)
    check(full, args.output)


if __name__ == '__main__':
    main()
