"""Compare native and Vulkan sidebar material at declared window coordinates."""
import argparse
import json
from pathlib import Path
import subprocess
import sys

import numpy as np
from PIL import Image

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'tools/visual-diff'))
from compare import measure, load

# All 218 columns including both rims, below the last native source list row.
# Neither the toolbar nor navigation text belongs to the optical test.
bounds = (8, 196, 226, 756)


def material(path):
    with Image.open(path) as image:
        if image.size != (1140, 764) or 'srgb' not in image.info:
            raise ValueError(f'Expected 1140 × 764 sRGB capture at {path}')
        panel = image.convert('RGBA').crop(bounds)
        if panel.getextrema()[3] != (255, 255):
            raise ValueError('Expected an opaque material region')
        return np.asarray(panel.convert('RGB'))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('showcase', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--reuse', type=Path, help='Prefix of saved -dark and -light runs')
    args = parser.parse_args()
    args.output.mkdir(exist_ok=True, parents=True)
    result = dict(status='validation pending', bounds_xyxy=bounds, cases={})
    for look in ('dark', 'light'):
        ref = root / 'reference/measurements/sidebar/spill' / look
        data = json.loads((ref / 'measurements.json').read_text())
        if (data['scale'] != 1 or not data['expanded']['key'] or '25F84' not in data['os']
                or data['expanded']['sidebar'] != [8, 8, 218, 748]):
            raise ValueError('Different reference conditions')
        for gap in ['neutral', *data['gaps']]:
            name = gap if gap == 'neutral' else f'gap{gap}'
            key = f'{look}-{name}'
            if args.reuse:
                target = Path(f'{args.reuse}-{look}') / (name + '.png')
            else:
                target = args.output / (key + '.png')
                run = subprocess.run([args.showcase.resolve(), '--appearance', look,
                                      '--sidebar-gap', str(gap), '--frames', '3', '--output', target],
                                     check=True, text=True, capture_output=True, timeout=60)
                if 'VUID-' in run.stdout + run.stderr:
                    raise RuntimeError(run.stdout + run.stderr)
            native = material(ref / (name + '.png'))
            frame, _, metadata = load(target)
            if frame.shape != (764, 1140, 3) or metadata['profile'] != 'sRGB':
                raise ValueError('Different Vulkan raster or color space')
            left, top, right, bottom = bounds
            candidate = frame[top:bottom, left:right]
            metrics, diff = measure(native, candidate)
            result['cases'][key] = metrics
            if gap in (28, -176):
                # Unscaled reference, candidate and absolute difference in reading order.
                Image.fromarray(np.concatenate([native, candidate, diff], axis=1)).save(
                    args.output / (key + '-pair.png'))
            print(key, 'SSIM', round(metrics['ssim'], 6), 'MAE', round(metrics['mae'], 4))
    (args.output / 'metrics.json').write_text(json.dumps(result, indent=2) + '\n')


if __name__ == '__main__':
    main()
