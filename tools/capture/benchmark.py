"""Measure default showcase pages with Vulkan timestamp queries."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
PAGES = ('Liquid Glass', 'Buttons', 'Controls', 'Text & Pickers', 'Menus & Popovers',
         'Dialogs', 'Lists & Tables', 'Type & Color', 'Motion', 'Comparison',
         'Diagnostics', 'Appearance', 'Windows', 'Catalogue', 'Video Player')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--build', type=Path, default=ROOT / 'build')
    parser.add_argument('--out', type=Path, default=ROOT / 'build/benchmark')
    parser.add_argument('--frames', type=int, default=100)
    args = parser.parse_args()
    if args.frames < 30:
        parser.error('At least 30 frames are needed to allow query warmup')
    exe = args.build / ('showcase.exe' if sys.platform == 'win32' else 'showcase')
    args.out.mkdir(parents=True, exist_ok=True)
    rows = []
    meta = dict(binary_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),
                requested_layers=os.environ.get('VK_INSTANCE_LAYERS', ''),
                frames_per_run=args.frames, results=rows)
    for i, name in enumerate((*PAGES, 'Glass fixture')):
        png = args.out / f'{i:02d}.png'
        job = ['--page',str(i)] if i < len(PAGES) else ['--sample','glass']
        run = subprocess.run([str(exe), *job, '--frames',str(args.frames),'--output', str(png)],
                             capture_output=True, text=True, timeout=120)
        log = run.stdout + run.stderr
        png.with_suffix('.log').write_text(log)
        run.check_returncode()
        if re.search(r'Validation Error|VUID-|\[vulkan\] Error', log):
            raise RuntimeError(f'Check validation log for {name}')
        m = re.search(r'(.+) (\d+)x(\d+) (\d+) frames, [\d.]+ ImGui FPS, GPU samples (\d+) '
                      r'median ([\d.]+) ms p95 ([\d.]+) ms', log)
        if not m or int(m[4]) != args.frames or not png.is_file():
            raise RuntimeError(f'Incomplete capture or timestamp queries unavailable for {name}')
        rows.append(dict(scene=name, device=m[1], width=int(m[2]), height=int(m[3]),
                         samples=int(m[5]), median_ms=float(m[6]), p95_ms=float(m[7])))
        print(name, m[6], m[7], flush=True)
    (args.out / 'gpu.json').write_text(json.dumps(meta, indent=2)+'\n')


if __name__ == '__main__':
    main()
