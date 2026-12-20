"""Vulkan capture isolation. Requires a working display, driver and host font."""
from pathlib import Path
import json
import subprocess
import sys
import tempfile

with tempfile.TemporaryDirectory(prefix='MacUI batch ') as output:
    root = Path(output)
    jobs = root / 'jobs.tsv'
    # Exceed the minimum sampler pool capacity. Re-enter the first context
    # after a press, active text selection and repeated photo registrations.
    samples = ['button', 'pressed/button', 'selected/text', 'inactive/optics/photo/glass',
               'dark/glass', 'mini/toggle', 'inactive/optics/photo/glass', 'button']
    jobs.write_text(''.join(f'{name}\t6\t{root / str(i)}.png\n'
                            for i,name in enumerate(samples)), encoding='utf-8')
    result = subprocess.run([sys.argv[1], '--batch', str(jobs)], check=True, timeout=90,
                            text=True, capture_output=True)
    if 'VUID-' in result.stdout+result.stderr:
        raise RuntimeError(result.stdout+result.stderr)
    for a,b in [(0,7),(3,6)]:
        for suffix in ('.png','.json'):
            if (root/f'{a}{suffix}').read_bytes()!=(root/f'{b}{suffix}').read_bytes():
                raise RuntimeError(f'Capture {b} inherited state from another job')
    if (root/'0.png').read_bytes()==(root/'1.png').read_bytes():
        raise RuntimeError('Pressed state missing')
    if json.loads((root/'5.json').read_text())['frame'] != [133,68,54,24]:
        raise RuntimeError('Switch activation bounds are not stable')
    jobs.write_text('button\t0\tunused.png\n', encoding='utf-8')
    if subprocess.run([sys.argv[1], '--batch', str(jobs)], timeout=5).returncode != 2:
        raise RuntimeError('Invalid frame limit accepted')
