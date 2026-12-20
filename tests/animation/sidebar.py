"""Compare the actual C++ layout to the native sidebar scanlines, without realigning time."""
import argparse
import csv
import json
import subprocess
from pathlib import Path

import numpy as np

root = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--exe', type=Path, default=root/'build/sidebar_test')
parser.add_argument('--out', type=Path, default=root/'tests/animation/sidebar.json')
parser.add_argument('--gate', action='store_true')
args = parser.parse_args()
samples = {}
text = subprocess.check_output([str(args.exe),'--trace'], text=True)
for fps, action, seconds, edge in csv.reader(text.splitlines()):
    samples.setdefault(('variable' if fps=='0' else fps, action), []).append((float(seconds), float(edge)))
native = json.loads((root/'reference/measurements/sidebar/analysis.json').read_text())
results = {}
passed = True
for (fps, action), frames in samples.items():
    t, x = np.array(frames).T
    direction = 1 if action == 'expand' else -1
    if (x[-1] - x[0])*direction != 226 or (direction*np.diff(x) < 0).any():
        raise ValueError('Wrong travel direction or incomplete motion')
    for appearance in ('active', 'dark'):
        ts, measured, detail = np.array(native[appearance][action]).T
        if not np.array_equal(measured,detail):
            raise ValueError('Native edge and detail coordinates disagree')
        # Clamp only outside the transition to the recorded resting endpoints.
        error = np.abs(np.interp(ts,t,x) - measured)
        def timing(time, positions):
            onset = float(time[np.flatnonzero(np.abs(positions-positions[0]) >= 1)[0]])
            settled = float(time[np.flatnonzero(np.abs(positions-positions[-1]) > 1)[-1]+1])
            return np.array([onset,settled,settled-onset])
        diff = 1000*np.abs(timing(t,x) - timing(ts,measured))
        tolerance = 1000*float(np.median(np.diff(ts[ts>=0])))
        ok = bool(error.max()<=1 and diff.max()<=tolerance)
        passed &= ok
        results[f'{appearance}/{action}/{fps}'] = dict(
            samples=len(ts), max_px=float(error.max()), rms_px=float(np.sqrt(np.mean(error**2))),
            onset_error_ms=diff[0], settling_error_ms=diff[1], duration_error_ms=diff[2],
            frame_ms=tolerance, within_tolerance=ok)
args.out.write_text(json.dumps(dict(source='C++ Sidebar::layout vs 25F84 native rim',
                                    results=results),indent=2)+'\n')
print(sum(r['within_tolerance'] for r in results.values()), 'of', len(results), 'within tolerance')
if args.gate and not passed:
    raise SystemExit(1)
