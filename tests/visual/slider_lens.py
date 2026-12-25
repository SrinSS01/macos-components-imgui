"""Compare whole NSSlider frames on solid and phase-shifted registration bars."""
from pathlib import Path
import argparse
import json
import shutil
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root/'tools/visual-diff'))
from compare import compare
from PIL import Image

parser = argparse.ArgumentParser()
parser.add_argument('--exe', type=Path, default=root/'build/showcase')
parser.add_argument('--output', type=Path, default=root/'tests/visual/slider-lens')
args = parser.parse_args()
out = args.output.resolve()
if out.is_relative_to((root/'reference').resolve()):
    parser.error("Use a separate output folder")
out.mkdir(exist_ok=True, parents=True)
native = root/'reference/measurements/slider-lens'
results = {}
with tempfile.TemporaryDirectory() as temp:
    jobs, pairs = [], []
    for trial in ('dark', 'light', 'blue-dark', 'blue-light'):
        mode = trial.split('-')[-1]
        group = mode + ('/blue' if trial.startswith('blue') else '')
        src = native/trial
        meta = json.loads((src/'shots.json').read_text())
        assert '25F84' in meta['os'] and meta['scale'] == 1
        for shot in meta['shots']:
            name = shot['name']
            if name.endswith('-rest') and name not in ('max-rest', 'min-rest'):
                continue
            assert shot['key']
            count = 6 if name == 'idle' else 36 if name == 'held' or name == shot['background'] else 65
            if name.endswith('-rest'):
                count = 130
            state = {6:'normal',36:'pressed',65:'dragging',130:'released'}[count]
            bg = 'bars-'+shot['background'] if shot['background']!='solid' else (
                '#2c2c2e' if mode=='dark' else '#eeeeee')
            info = {key:meta[key] for key in ('frame','scale','appearance','controlSize',
                    'increaseContrast','reduceTransparency','reduceMotion')}
            info.update(osBuild='25F84', component='slider', state=state, active=shot['key'],
                        width=320, height=160, colorSpace='sRGB', background=bg,
                        accent='#'+''.join(f'{round(c*255):02x}' for c in meta['accent']),
                        value=round(shot['value'],6), source=str((src/(name+'.png')).relative_to(root)))
            key = trial+'-'+name
            ref, dst = Path(temp)/(key+'.png'), out/(key+'.png')
            shutil.copyfile(src/(name+'.png'), ref)
            ref.with_suffix('.json').write_text(json.dumps(info))
            jobs.append(f"tracking/{group}/lens/{name.removesuffix('-rest')}/slider\t{count}\t{dst}\n")
            pairs.append((ref,dst))
    plan = Path(temp)/'lens.tsv'
    plan.write_text(''.join(jobs))
    run = subprocess.run([str(args.exe),'--batch',str(plan)],capture_output=True,text=True,timeout=180)
    if run.returncode or 'VUID-' in run.stderr+run.stdout:
        raise RuntimeError(run.stderr+run.stdout)
    for ref,dst in pairs:
        m = compare(ref,dst,out/dst.stem)
        if m['blockers']:
            raise ValueError((dst.stem,m['blockers']))
        results[dst.stem] = {k:m[k] for k in ('ssim','mae','edge_max_px','changed_pixels','status')}
        print(dst.stem,round(m['ssim'],6),round(m['mae'],4),m['edge_max_px'])
(out/'summary.json').write_text(json.dumps(results,indent=2)+'\n')

# Check pixels *under* the lifted thumb beyond its center. A center-clipped
# fill, a white opaque thumb or a transparent, unwarped sample fails here.
for mode in ('dark','light'):
    def pixel(case, x, y):
        with Image.open(out / (mode+'-'+case+'.png')) as image:
            return image.getpixel((x,y))[:3]
    if any(abs(r-g)>25 for x in range(81,90) for r,g,b in [pixel('min',x,80)]):
        raise AssertionError('Accent left at minimum')
    if any(r-g<90 for x in range(231,238) for r,g,b in [pixel('max',x,80)]):
        raise AssertionError('Fill stops under the maximum thumb')
    for case, x in [('horizontal',160),('horizontal-drag',177)]:
        if pixel(case,x,71)[1]-pixel(case,x,88)[1] < 80:
            raise AssertionError('Expected reversed registration bars inside the lens')

# Probe above the rail and below the lower lip. Both blue and pink frames
# share the same neutral backdrop, so the signed differences isolate tint.
for mode in ('dark', 'light'):
    def color(case, x, y):
        with Image.open(out / (case+'.png')) as image:
            return image.getpixel((x,y))[:3]

    pink, blue = mode+'-held', 'blue-'+mode+'-held'
    for x, y in [(152,75), (160,92), (160,70)]:
        p, b = color(pink,x,y), color(blue,x,y)
        if not (p[0] > b[0] and b[2] > p[2]):
            raise AssertionError(f'{mode} accent response missing at {x},{y}')
    for prefix in (mode, 'blue-'+mode):
        # The illuminated side changes with the fill. Compare matching
        # thumb-local coordinates at 0%, 50% and 100% travel.
        def tint(case, x):
            r, _, b = color(prefix+'-'+case,x,75)
            return b-r if prefix.startswith('blue') else r-b
        if not (tint('held',152) > tint('held',168) and
                tint('max',238) > tint('held',168) and
                tint('held',152) > tint('min',82)):
            raise AssertionError(f'{prefix} scatter disconnected from rail')
