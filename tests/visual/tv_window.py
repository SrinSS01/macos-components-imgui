"""Measure the entire TV window plus fixed control regions at native pixels.

Use --desktop with the unchanged 1920x1080 reference. The personal desktop
is deliberately not distributed. Neither raster is transformed or matched.
"""
import argparse
import json
from pathlib import Path
import sys

import numpy as np
from PIL import Image

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'tools' / 'visual-diff'))
from compare import load, measure

# Window bounds measured from both straight edges of the supplied full PNG.
frame = (65, 30, 1851, 1041)
regions = dict(play=(878, 472, 96, 96), backward=(750, 488, 64, 64),
               forward=(1038, 488, 64, 64), picture_and_share=(40, 32, 69, 34),
               volume=(1662, 32, 149, 34), subtitles_and_audio=(1730, 947, 81, 36),
               title=(40, 935, 210, 53), timeline=(32, 990, 1790, 26),
               added_fullscreen=(117, 32, 34, 34))


def region(image, box):
    x, y, w, h = box
    return image[y:y+h, x:x+w]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('candidate', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--desktop', required=True, type=Path)
    args = parser.parse_args()
    original, _, source = load(args.desktop)
    if source['sha256'] != '0fc004baa0f4b6a454b8fcadf10b4efcd67000479956f312f13127e62254f0eb':
        raise ValueError('Expected the unmodified Apple TV desktop reference')
    native = region(original, frame)
    candidate, _, info = load(args.candidate)
    result, diff = measure(native, candidate)
    result.update(status='validation pending', reference=source, frame=frame, vulkan=info,
                  limitations=['Native build and physical display scale not recorded',
                               'Additional full-screen button and host window chrome differ'])
    result['regions'] = {}
    for name, box in regions.items():
        metrics, _ = measure(region(native, box), region(candidate, box))
        result['regions'][name] = dict(bounds=box, **metrics)
        print(name, 'MAE', round(metrics['mae'], 3), 'SSIM', round(metrics['ssim'], 5))
    args.output.mkdir(parents=True, exist_ok=True)
    Image.fromarray(np.max(diff, axis=2)).save(args.output/'absolute.png')
    (args.output/'metrics.json').write_text(json.dumps(result, indent=2)+'\n')


if __name__ == '__main__':
    main()
