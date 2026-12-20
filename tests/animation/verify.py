#!/usr/bin/env python3
"""Audit archived switch replay evidence without re-rendering or changing its gates."""
import argparse
import json
import math
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / 'tools/parameter-fitting'))
from switch_motion import report


def verify(condition, label):
    if not condition:
        raise ValueError(label)


def check(rate, model, shared):
    # Recompute all samples, SHA-256 digests, timing and displacement gates.
    archived = json.loads((HERE / f'switch-{rate}.json').read_text())
    measured = report(ROOT / 'reference/recordings/toggle', HERE / rate)
    for key in ('metadata', 'candidate_metadata', 'samples', 'candidate_samples', 'comparison'):
        verify(measured[key] == archived[key], f'{rate}: stale {key}')
    meta = archived['candidate_metadata']
    verify(meta['capture'] == 'Vulkan' and meta['cadence'] == rate,
           f'{rate}: incorrect capture source')
    verify(meta['frame'] == archived['metadata']['frame'], f'{rate}: different track')
    rows = archived['candidate_samples']
    verify(len(list((HERE / rate).glob('*.png'))) == len(rows),
           f'{rate}: unexpected PNG count')
    # The spring replay starts at activation, after the pre-trigger image.
    trajectory = model['cadences'][rate]['trajectory_s_x_y']
    verify(len(trajectory) >= len(rows)-1, f'{rate}: incomplete model trace')
    errors = []
    for row, (t, x, y) in zip(rows[1:], trajectory):
        verify(abs(t-row['seconds']) <= 1e-10, f'{rate}: different clocks')
        errors.append(math.hypot(x-row['x_px'], y-row['y_px']))
        stamp = round(row['seconds'] * 1e9)
        shared.setdefault(stamp, {})[rate] = row['sha256']
    print(f"{rate}: {len(rows)} frames, peak centroid vs model {max(errors):.4f} px, "
          f"native tolerance {measured['comparison']['within_tolerance']}")


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    rates = ('30', '60', '120', 'variable')
    parser.add_argument('--cadence', choices=rates, nargs='+', default=rates)
    args = parser.parse_args()
    replay = json.loads((ROOT / 'tests/visual/results/replay.json').read_text())
    shared = {}
    for key in args.cadence:
        check(key, replay, shared)
    sets = [values for values in shared.values() if len(values) > 1]
    different = [s for s in sets if len(set(s.values())) > 1]
    print(f'{len(sets)} shared activation-relative instants, '
          f'{len(different)} with nonidentical PNG bytes across cadences')
