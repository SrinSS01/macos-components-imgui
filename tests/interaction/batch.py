"""Vulkan capture isolation. Requires a working display and driver."""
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
    # Replay a quick click and a drag ending on the opposite side.
    cases = [('click/dark/toggle', 45, 1), ('tracking/dark/toggle', 92, 0),
             ('tracking/dark/toggle', 130, 1), ('tracking/dark/slider', 92, .737037),
             ('tracking/dark/slider', 130, .737037), ('click/dark/slider', 45, .5)]
    jobs.write_text(''.join(f'{key}\t{frames}\t{root}/thumb{i}.png\n'
                            for i,(key,frames,_) in enumerate(cases)), encoding='utf-8')
    result = subprocess.run([sys.argv[1], '--batch', str(jobs)], check=True, timeout=60,
                            text=True, capture_output=True)
    if 'VUID-' in result.stdout+result.stderr:
        raise RuntimeError(result.stdout+result.stderr)
    for i,(_,_,value) in enumerate(cases):
        if json.loads((root/f'thumb{i}.json').read_text())['value'] != value:
            raise RuntimeError(f'Incorrect pointer result for {cases[i]}')
    for a,b in [(1,2),(3,4)]:
        if (root/f'thumb{a}.png').read_bytes()==(root/f'thumb{b}.png').read_bytes():
            raise RuntimeError('Held and released frames are identical')
    jobs.write_text('button\t0\tunused.png\n', encoding='utf-8')
    if subprocess.run([sys.argv[1], '--batch', str(jobs)], timeout=5).returncode != 2:
        raise RuntimeError('Invalid frame limit accepted')

    # Each click resolves a live enabled item. Delete exists only on Buttons,
    # and Allow notifications only on Controls. Revisiting Buttons is a no-op.
    route = ['Buttons', 'Buttons', 'Controls', 'Back', 'Delete', 'Forward',
             'Allow notifications', 'Back', 'Back', 'Reset']
    clicks = [arg for name in route for arg in ('--click', name)]
    result = subprocess.run([sys.argv[1], *clicks, '--frames', '55',
                             '--output', str(root/'history.png')],
                            check=True, capture_output=True, text=True, timeout=45)
    if 'VUID-' in result.stdout + result.stderr:
        raise RuntimeError('Vulkan validation error during navigation')

    # Enter through the sidebar. Pause only exists during playback, and Top
    # returns the moving header to the viewport before using Back.
    route = ['Scroll Edge', 'Play', 'Scroll', 'Opaque', 'Blur', 'Pause',
             'Scroll', 'Top', 'Back', 'Forward', 'Opaque']
    clicks = [arg for name in route for arg in ('--click', name)]
    result = subprocess.run([sys.argv[1], *clicks, '--frames', '58',
                             '--output', str(root/'scroll-edge.png')],
                            check=True, capture_output=True, text=True, timeout=45)
    if 'VUID-' in result.stdout + result.stderr:
        raise RuntimeError('Vulkan validation error during toolbar transitions')
