"""Exercise the elevated desktop switch at 4x. These are behavioral checks,
independent of the macOS capture gates in thumb.py.
"""
from pathlib import Path
import argparse
import json
import subprocess
import tempfile

from PIL import Image


def check(exe, out):
    out.mkdir(parents=True, exist_ok=True)
    phases = {'off': 36, 'on': 95, 'released': 130}
    with tempfile.TemporaryDirectory() as tmp:
        plan = Path(tmp)/'switch.tsv'
        plan.write_text(''.join(
            f'tracking/dark/green4x/toggle\t{count}\t{out}/{phase}.png\n'
            for phase, count in phases.items()))
        run = subprocess.run([str(exe.resolve()), '--batch', str(plan)],
                             text=True, capture_output=True, timeout=120)
        if run.returncode or 'VUID-' in run.stderr + run.stdout:
            raise RuntimeError(run.stderr + run.stdout)
    for phase in phases:
        shot = json.loads((out/(phase+'.json')).read_text())
        if shot['scale'] != 4 or shot['frame'] != [13, 8, 54, 24]:
            raise ValueError('Unexpected desktop switch geometry')
        if bool(shot['value']) != (phase == 'released'):
            raise AssertionError('Drag preview should only commit on release')
    with Image.open(out/'on.png') as on, Image.open(out/'off.png') as off:
        # The upper shoulder darkens continuously into the center, and
        # the projected rail leaves a neutral outer wall and a bright lip.
        g = [on.getpixel((191, y))[1] for y in (48, 54, 80)]
        if not g[0] < g[1] < g[2]:
            raise AssertionError('Upper arc lost its transmission gradient')
        if on.getpixel((275, 80))[1] >= g[0] or on.getpixel((191, 20))[1] <= g[0]:
            raise AssertionError('Missing wall or reflected upper lip')
        if off.getpixel((124, 80))[1] >= g[0]:
            raise AssertionError('Off rail inherited the illuminated band')
        if on.getpixel((191, 149))[1] >= on.getpixel((5, 149))[1]:
            raise AssertionError('Missing dark-card shadow')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('showcase', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    if args.output.resolve().is_relative_to((Path(__file__).resolve().parents[2]/'reference').resolve()):
        parser.error('Use an output outside the native archive')
    check(args.showcase, args.output.resolve())
