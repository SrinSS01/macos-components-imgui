#!/usr/bin/env python3
"""Render deterministic switch traces using the production Vulkan showcase."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
FITTER = ROOT / 'tools/parameter-fitting/switch_motion.py'
RATES = ('60', '30', '120', 'variable')


def times(rate, duration):
    steps = [1.0 / x for x in ((30, 120, 75, 60, 90) if rate == 'variable'
                                else (int(rate),))]
    result = [-steps[0], 0.0]
    while result[-1] < duration:
        if len(result) >= 241:
            raise ValueError('Motion timebase did not advance as expected')
        result.append(result[-1] + steps[(len(result)-2) % len(steps)])
    return result


def batch(executable, rates, directory, duration):
    # Replay each prefix within one host session. Rendering still uses the
    # widget's ordinary per-frame state and the same Vulkan image readback.
    manifest = directory / 'switch.tsv'
    with manifest.open('w', encoding='utf-8', newline='') as out:
        for rate in rates:
            folder = directory / rate
            folder.mkdir()
            for index in range(len(times(rate, duration))):
                path = folder / f'{index:04d}.png'
                if any(c in str(path) for c in '\r\n\t'):
                    raise ValueError('Output paths cannot contain tabs or newlines')
                out.write(f'motion/{rate}\t{index+1}\t{path}\n')
    subprocess.run([str(executable), '--batch', str(manifest)], check=True, timeout=900)


def collect(rate, target, duration):
    timestamps = []
    first = None
    for index, expected in enumerate(times(rate, duration)):
        sidecar = target / f'{index:04d}.json'
        current = json.loads(sidecar.read_text())
        timestamp = current.pop('seconds')
        if not abs(timestamp - expected) < 1e-10:
            raise ValueError(f'Unexpected simulation timestamp at frame {index}')
        if index == 0:
            first = current
        elif current != first:
            raise ValueError(f'Capture conditions changed at frame {index}')
        timestamps.append(timestamp)
        sidecar.unlink()  # Consolidate into the same frames.json format as the native take.
    first.update(timestamps=timestamps, triggerTime=0, cadence=rate,
                 timebase='seconds on deterministic simulation clock',
                 trigger='MacUI toggle value set true on second frame')
    (target / 'frames.json').write_text(json.dumps(first, indent=2) + '\n')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--build', type=Path, default=ROOT / 'build')
    parser.add_argument('--output', type=Path, default=ROOT / 'tests/animation')
    parser.add_argument('--cadence', choices=RATES, nargs='+', default=RATES)
    parser.add_argument('--keep-all', action='store_true')
    parser.add_argument('--gate', action='store_true')
    args = parser.parse_args()
    if args.output.resolve().is_relative_to((ROOT / 'reference').resolve()):
        parser.error('Keep candidate frames separate from native references.')
    args.output.mkdir(exist_ok=True, parents=True)
    native = ROOT / 'reference/recordings/toggle'
    info = json.loads((native / 'frames.json').read_text())
    duration = max(.8, info['timestamps'][-1] - info['triggerTime'])
    passed = True
    exe = args.build / ('showcase.exe' if sys.platform == 'win32' else 'showcase')
    with tempfile.TemporaryDirectory(dir=args.output) as temp:
        rates = list(dict.fromkeys(args.cadence))
        batch(exe, rates, Path(temp).resolve(), duration)
        for rate in rates:
            folder = Path(temp) / rate
            report = Path(temp) / f'switch-{rate}.json'
            collect(rate, folder, duration)
            result = subprocess.run([sys.executable, str(FITTER), str(native),
                                     str(report), '--candidate', str(folder)],
                                    stdout=subprocess.DEVNULL)
            # The fitter exits 1 for a measured tolerance failure. A missing
            # report or unexpected code is a separate execution failure.
            if result.returncode not in (0, 1) or not report.exists():
                raise RuntimeError(f'Cannot compare {rate} replay')
            data = json.loads(report.read_text())
            ok = data['comparison']['within_tolerance']
            if result.returncode != int(not ok):
                raise RuntimeError('Inconsistent fitter result')
            if rate == '60' or args.keep_all or (args.output / rate).exists():
                shutil.copytree(folder, args.output / rate, dirs_exist_ok=True)
            shutil.copy2(report, args.output / report.name)
            print(rate, len(data['candidate_samples']), data['comparison'], flush=True)
            passed &= ok
    return int(args.gate and not passed)


if __name__ == '__main__':
    sys.exit(main())
