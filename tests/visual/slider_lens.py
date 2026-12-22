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
    for mode in ('dark', 'light'):
        src = native/mode
        meta = json.loads((src/'shots.json').read_text())
        assert '25F84' in meta['os'] and meta['scale'] == 1
        for shot in meta['shots']:
            name = shot['name']
            if name.endswith('-rest'):
                continue
            assert shot['key']
            count = 6 if name == 'idle' else 36 if name == 'held' or name == shot['background'] else 65
            state = {6:'normal',36:'pressed',65:'dragging'}[count]
            bg = 'bars-'+shot['background'] if shot['background']!='solid' else (
                '#2c2c2e' if mode=='dark' else '#eeeeee')
            info = {key:meta[key] for key in ('frame','scale','appearance','controlSize',
                    'increaseContrast','reduceTransparency','reduceMotion')}
            info.update(osBuild='25F84', component='slider', state=state, active=shot['key'],
                        width=320, height=160, colorSpace='sRGB', background=bg,
                        accent='#'+''.join(f'{round(c*255):02x}' for c in meta['accent']),
                        value=round(shot['value'],6), source=str((src/(name+'.png')).relative_to(root)))
            key = mode+'-'+name
            ref, dst = Path(temp)/(key+'.png'), out/(key+'.png')
            shutil.copyfile(src/(name+'.png'), ref)
            ref.with_suffix('.json').write_text(json.dumps(info))
            jobs.append(f'tracking/{mode}/lens/{name}/slider\t{count}\t{dst}\n')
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
