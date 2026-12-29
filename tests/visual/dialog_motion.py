#!/usr/bin/env python3
"""Replay dialog transitions on the showcase's 60 Hz clock and compare native observations."""
import argparse
import json
from pathlib import Path
import subprocess
import sys

import numpy as np
from PIL import Image

root = Path(__file__).resolve().parents[2]
native = root / 'reference/measurements/dialog'
output = root / 'tests/visual/dialog'
work = root / 'build-dialog'
sys.path.insert(0, str(native))
from motion import extract, measure

title = 'Are you sure you want to turn Bluetooth off?'
# Zero-based frame 8 releases Open dialog. Four neutral clicks on the panel advance the
# simulation through the entire entrance before releasing Cancel at frame 33.
sequences = [('opening', 8, range(9, 26)), ('dismissal', 33, range(34, 52))]


def comparison(prefixes):
    """Native on the left, Vulkan on the right, no registration search or scaling."""
    images, delays = [], []
    for prefix, (name, trigger, frames) in zip(prefixes, sequences):
        meta = json.loads(Path(prefix+'.json').read_text())
        origin = extract(prefix, name == 'opening')['originSeconds']
        times = (np.array(meta['seconds']) - origin) * 1000
        pixels = np.memmap(prefix+'.bgra', dtype='uint8', mode='r').reshape(-1, 360, 480, 4)
        for count in frames:
            tick = count-trigger
            nearest = np.argmin(abs(times - tick*1000/60))
            a = pixels[nearest, 39:289, 70:410, 2::-1]
            with Image.open(work / f'frame-{count}.png') as image:
                b = np.asarray(image)[257:507, 400:740, :3]
            images.append(Image.fromarray(np.hstack([a, b])))
            delays.append(round((tick+1)*1000/60) - round(tick*1000/60))
        delays[-1] += 650  # Hold settled states for inspection.
    images[0].save(output / 'motion.webp', save_all=True, append_images=images[1:],
                   loop=0, lossless=True, duration=delays)


def replay(executable):
    work.mkdir(exist_ok=True)
    reference = json.loads((native / 'motion.json').read_text())
    report = {}
    for name, trigger, frames in sequences:
        samples = np.array(reference[name]['frames'], dtype=float)
        timed = []
        for count in frames:
            path = work / f'frame-{count}.png'
            if executable:
                cmd = [executable, '--page', 'Dialogs', '--appearance', 'light',
                       '--click', 'Solid', '--click', 'Open dialog']
                if name == 'dismissal':
                    cmd.extend(['--click', title] * 4 + ['--click', 'Cancel'])
                subprocess.run([*cmd, '--frames', str(count), '--output', path], check=True)
            with Image.open(path) as image:
                assert image.size == (1140, 764)
                # Native sheet center is (240,164), below the 32 pt title bar.
                chart = np.asarray(image)[218:578, 330:810]
            # Release occurs at the start of this interval. Model display at
            # its end, and preserve the submission clock separately below.
            timed.append([(count-trigger)*1000/60, *measure(chart)])
        actual = np.array(timed, dtype=float)
        submission = np.array([(count-1-trigger)*1000/60 for count in frames])

        def errors(column, times=actual[:, 0]):
            # Only interpolate between observed native samples. A transparent
            # frame has no measurable width. Preserve null values in the report.
            predicted = np.interp(times, samples[:, 0], samples[:, column],
                                  left=np.nan, right=np.nan)
            return np.abs(predicted-actual[:, column])

        width = errors(1)
        report[name] = dict(release_frame_zero_based=trigger,
                            submission_ms=submission.tolist(),
                            submission_width_max_px=float(np.nanmax(errors(1, submission))),
                            submission_opacity_max_error=float(np.nanmax(errors(5, submission))),
                            sample_clock="end of 60 Hz interval, modeled",
                            columns=reference['columns'], frames=timed,
                            comparable_widths=int(np.isfinite(width).sum()),
                            width_mae_px=float(np.nanmean(width)),
                            width_max_px=float(np.nanmax(width)),
                            opacity_max_error=float(np.nanmax(errors(5))),
                            veil_max_error=float(np.nanmax(errors(4))))
        assert 0 < actual[0, 5] < 1, 'transition missed its release frame'
        if name == 'opening':
            i = np.nanargmax(actual[:, 1])
            report[name].update(peak_ms=actual[i, 0], peak_width_px=int(actual[i, 1]))
            assert actual[i, 1] == 264 and abs(actual[i, 0]-150) <= 1000/60
            assert actual[-1, 1] == 260
        else:
            assert actual[-1, 5] == 0 and np.all(np.diff(actual[:, 5]) < 0)
        print(name, 'max width error', report[name]['width_max_px'],
              'max opacity error', report[name]['opacity_max_error'])
    (output / 'motion.json').write_text(json.dumps(report, indent=2, allow_nan=False)+'\n')


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--executable', type=Path, default=root / 'build-desktop/showcase')
    cli.add_argument('--reuse', action='store_true')
    cli.add_argument('--compare', nargs=2, metavar=('OPEN_PREFIX', 'CLOSE_PREFIX'))
    args = cli.parse_args()
    replay(None if args.reuse else args.executable)
    if args.compare:
        comparison(args.compare)
