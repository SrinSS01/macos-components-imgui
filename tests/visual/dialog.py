#!/usr/bin/env python3
"""Full SwiftUI confirmation and shadow comparisons, 25F84 at 1x."""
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

native = root / 'reference/measurements/dialog'
work = root / 'build-dialog'
output = root / 'tests/visual/dialog'
# Contiguous 40 pt surround, including the cast shadow. Both origins follow
# from centering a 260 x 170 dialog in the declared host. No image registration.
origins = {'swiftui': (110, 79), 'vulkan': (553, 286)}


def crop(image, key):
    x, y = origins[key]
    return image[y-40:y+210, x-40:x+300]


def run(exe):
    work.mkdir(exist_ok=True)
    output.mkdir(exist_ok=True)
    cases = {}
    for appearance in ('dark', 'light'):
        for bg, button in [('solid', 'Solid'), ('pattern', 'Stripes')]:
            case = f'{bg}-{appearance}'
            path = work / f'{appearance}-{button}.png'
            if exe:
                subprocess.run([exe, '--page', 'Dialogs', '--appearance', appearance,
                                '--click', button, '--frames', '30', '--output', path], check=True)
            a, _, _ = load(native / f'{case}-scene.png')
            b, _, _ = load(path)
            assert a.shape == (360, 480, 3) and b.shape == (764, 1140, 3)
            a, b = crop(a, 'swiftui'), crop(b, 'vulkan')
            metrics, diff = measure(a, b)
            panel = np.s_[40:210, 40:300]
            inner, _ = measure(a[panel], b[panel])
            passed = all(m['ssim'] >= .99 and m['delta_e_2000_median'] <= 1 and
                         m['edge_max_px'] is not None and m['edge_max_px'] <= 1
                         for m in (metrics, inner))
            cases[case] = dict(surround=metrics, panel=inner, within_image_tolerance=passed)
            print(case, 'SSIM', metrics['ssim'], inner['ssim'], 'MAE', inner['mae'],
                  'edge max', inner['edge_max_px'])
            amplified = np.minimum(diff.astype(int) * 8, 255).astype('uint8')
            Image.fromarray(np.hstack((a, b, amplified))).save(output / f'{case}.png')
    # The supplied System Settings crop has no known host color/profile.
    # Keep this direct comparison separate from the matched SwiftUI runs.
    user, _, _ = load(native / 'bluetooth.png')
    current, _, _ = load(work / 'dark-Solid.png')
    user = user[9:179, 7:267]
    current = crop(current, 'vulkan')[40:210, 40:300]
    comparison, _ = measure(user, current)
    Image.fromarray(np.hstack((user, current))).save(output / 'bluetooth.png')
    report = dict(origins=origins, scale=1, panel_size=[260, 170], surround_points=40, cases=cases,
                  user_crop_unmatched_background=comparison)
    (output / 'metrics.json').write_text(json.dumps(report, indent=2, allow_nan=False) + '\n')
    return all(m['within_image_tolerance'] for m in cases.values())


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--executable', type=Path, default=root / 'build-desktop/showcase')
    cli.add_argument('--reuse', action='store_true')
    cli.add_argument('--require-tolerance', action='store_true')
    args = cli.parse_args()
    if not run(None if args.reuse else args.executable) and args.require_tolerance:
        raise SystemExit(1)
