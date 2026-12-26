"""Replay the two user-supplied menu captures using declared panel geometry."""
import argparse
import json
from pathlib import Path
import subprocess
import sys

from PIL import Image

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'tools' / 'visual-diff'))
from compare import load, measure

# Native panel bounds in the original 233 x 339 captures. Include the entire
# panel and pointer. Desktop pixels outside each panel are not part of this test.
cases = {
    'subtitles': ((35, 39, 192, 294), ['--click', 'Subtitles']),
    'audio': ((14, 135, 213, 198), ['--click', 'Audio options', '--hold', 'French (Canada) AD']),
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('showcase', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    args.output.mkdir(exist_ok=True, parents=True)
    for key, ((x, y, width, height), actions) in cases.items():
        ref = root / 'reference/measurements/player/tv' / (key + '.png')
        target = args.output / (key + '.png')
        run = subprocess.run([args.showcase.resolve(), '--player-reference', 'tv-wide',
                              *actions, '--frames', '22', '--output', target],
                             check=True, capture_output=True, text=True, timeout=60)
        if 'VUID-' in run.stdout + run.stderr:
            raise RuntimeError(run.stdout + run.stderr)
        original, _, source = load(ref)
        frame, _, model = load(target)
        if original.shape[:2] != (339, 233) or frame.shape[:2] != (1041, 1851):
            raise ValueError('Unexpected raster size')
        # The overlay deliberately leaves four points inside the video.
        left, top = 1851 - width - 4, 1041 - height - 4
        panel = frame[top:top+height, left:left+width]
        report, diff = measure(original[y:y+height, x:x+width], panel)
        report.update(status='validation pending', reference=source, candidate=model,
                      native_origin=[x, y], candidate_origin=[left, top],
                      limitations=['Native pointer included', 'Build and scale unconfirmed',
                                   'Panel-only comparison, ignores placement differences'])
        (args.output / (key + '.json')).write_text(json.dumps(report, indent=2) + '\n')
        Image.fromarray(panel).save(args.output / (key + '-panel.png'))
        Image.fromarray(diff).save(args.output / (key + '-absolute.png'))
        print(key, 'SSIM', report['ssim'], 'MAE', report['mae'])


if __name__ == '__main__':
    main()
