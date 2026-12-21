"""Run real ImGui pointer gestures, compare the entire Vulkan and AppKit windows."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root/'tools/visual-diff'))
from compare import compare

native = root/'reference/measurements/held'
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--output', type=Path, default=root/'tests/visual/thumb')
parser.add_argument('--exe', type=Path, default=root/'build/showcase')
args = parser.parse_args()
out = args.output.resolve()
if out.is_relative_to((root/'reference').resolve()):
    parser.error('Output must be outside reference')
out.mkdir(parents=True,exist_ok=True)
analysis = json.loads((native/'analysis.json').read_text())
summary = {}
with tempfile.TemporaryDirectory() as temp:
    jobs = []
    cases = []
    for control in ['slider','toggle']:
        for appearance in ['dark','light']:
            key = control+'-'+appearance
            folder = native/key
            meta = json.loads((folder/'frames.json').read_text())
            assert '25F84' in meta['os'] and 'sRGB' in meta['capture']
            assert meta['key'] and all(e['key'] for e in meta['events'])
            for step, (state, count) in enumerate([('pressed',36),('dragging',65),('dragging',95)]):
                name = key+'-'+['held','mid','drag'][step]
                index = analysis[key]['lastFrameBeforeEvent'][step+1]
                source = folder/f'{index:04}.png'
                ref = Path(temp)/(name+'.png')
                shutil.copyfile(source,ref)
                sidecar = {k:meta[k] for k in ('appearance','controlSize','background','scale',
                          'frame','reduceMotion','reduceTransparency','increaseContrast')}
                sidecar.update(osBuild='25F84',component=control,state=state,active=True,
                               width=meta['size'][0],height=meta['size'][1],colorSpace='sRGB',
                               accent='#'+''.join(f'{round(c*255):02x}' for c in meta['accent']),
                               source=str(source.relative_to(root)),
                               value=round(meta['events'][step+1]['value'],6))
                ref.with_suffix('.json').write_text(json.dumps(sidecar))
                dest = out/(name+'.png')
                jobs.append(f'tracking/{appearance}/{control}\t{count}\t{dest}\n')
                cases.append((ref,dest))
    batch = Path(temp)/'thumb.tsv'
    batch.write_text(''.join(jobs))
    subprocess.run([str(args.exe),'--batch',str(batch)],check=True)
    for ref,dest in cases:
        m = compare(ref,dest,out/dest.stem)
        summary[dest.stem] = {k:m[k] for k in ('ssim','edge_max_px','mae','max_abs','status','blockers')}
        print(dest.stem, round(m['ssim'],6), round(m['edge_max_px'],2), round(m['mae'],4),m['blockers'])
(out/'summary.json').write_text(json.dumps(summary,indent=2)+'\n')
if any(m['blockers'] for m in summary.values()):
    raise SystemExit('Capture conditions differ')
