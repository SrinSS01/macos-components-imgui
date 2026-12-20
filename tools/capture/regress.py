#!/usr/bin/env python3
"""Produce fresh, paired artifacts with the Vulkan showcase and full-raster metrics."""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'tools/visual-diff'))
from suite import suite

native = root / 'reference/screenshots'


def supported(path):
    """Only submit conditions the showcase knows how to reproduce."""
    group = path.parent.as_posix()
    if group.startswith(('optics/', 'dark/optics/', 'inactive/optics/', 'inactive/dark/optics/')):
        return path.stem == 'glass'
    if group.startswith('accent/'):
        return path.stem in ('toggle', 'prominent')
    if group in ('small', 'mini', 'large', 'extraLarge'):
        return path.stem in ('button', 'prominent', 'checkbox', 'radio', 'toggle',
                             'combo', 'search', 'secure', 'text', 'menu', 'progress',
                             'segmented', 'slider', 'spinner', 'stepper')
    if group == 'pressed':
        return path.stem in ('prominent', 'destructive', 'button', 'icon', 'checkbox',
                             'radio', 'disclosure')
    if group == 'hovered':
        return path.stem in ('button', 'toggle', 'menu')
    if group in ('selected', 'focused'):
        return path.stem in ('text', 'search', 'secure') or (
            group == 'selected' and path.stem == 'disclosure')
    if group not in ('.', 'dark', 'disabled', 'off', 'inactive'):
        return False
    return path.stem in (
        'button menu popover glass toggle checkbox mixed radio segmented text search '
        'secure numeric slider stepper progress spinner prominent destructive borderless '
        'toggleButton swiftButton help icon label combo date time color disclosure '
        'level circular editor separator group swiftToggle swiftGlass pulldown'
    ).split()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--build', type=Path, default=root / 'build')
    parser.add_argument('--output', type=Path, default=root / 'tests/visual/current')
    parser.add_argument('--gate', action='store_true')
    args = parser.parse_args()
    if args.output.resolve().is_relative_to((root / 'reference').resolve()):
        parser.error('Use an output directory separate from the reference archive.')
    args.output.mkdir(parents=True, exist_ok=True)
    # Keep the previous report intact if a renderer process fails. Build the
    # summary from this run alone so a stale PNG cannot supply a missing case.
    with tempfile.TemporaryDirectory(dir=args.output) as temp:
        folder = Path(temp)
        captures = folder / 'vulkan'
        targets = []
        for path in sorted(native.rglob('*.png')):
            key = path.relative_to(native)
            if not supported(key):
                continue
            target = captures / key
            target.parent.mkdir(parents=True, exist_ok=True)
            targets.append((key, target))
        jobs = folder / 'samples.tsv'
        with jobs.open('w', encoding='utf-8', newline='') as stream:
            for key, target in targets:
                if any(c in str(target) for c in '\r\n\t'):
                    raise ValueError('Output paths cannot contain tabs or newlines')
                stream.write(f"{key.with_suffix('').as_posix()}\t6\t{target}\n")
        exe = 'showcase.exe' if sys.platform == 'win32' else 'showcase'
        subprocess.run([str(args.build / exe), '--batch', str(jobs)],
                       check=True, timeout=600)
        for key, target in targets:
            if not target.is_file() or not target.with_suffix('.json').is_file():
                raise RuntimeError(f'Incomplete capture {key}')
        result = suite(native, captures, folder / 'report')
        for name in ('vulkan', 'report'):
            shutil.copytree(folder / name, args.output / name, dirs_exist_ok=True)
    print(result['passed_count'], 'passing out of', len(result['cases']),
          'reference cases including unsupported conditions')
    if args.gate:
        return int(result['passed_count'] != len(result['cases']))
    return 0


if __name__ == '__main__':
    sys.exit(main())
