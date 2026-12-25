"""Build a portable inspection sheet from two slider_lens.py output directories."""
import argparse
import base64
import hashlib
import json
from pathlib import Path
import numpy as np
from PIL import Image

root = Path(__file__).resolve().parents[2]


def png(path, expected=None):
    data = path.read_bytes()
    if expected and hashlib.sha256(data).hexdigest() != expected:
        raise ValueError(f'Image changed since comparison: {path}')
    return 'data:image/png;base64,' + base64.b64encode(data).decode()


def diagnostics(native, rendered, center):
    """Extra local errors for 1x regular size. All acceptance gates use full frames."""
    with Image.open(native) as a, Image.open(rendered) as b:
        difference = np.abs(np.asarray(a.convert('RGB'), dtype=float) - np.asarray(b.convert('RGB')))
    y, x = np.mgrid[0:160, 0:320]
    dy = y + .5 - 80
    distance = np.hypot(np.maximum(abs(x-center)-2.5, 0), dy) - 10
    regions = dict(thumb=distance < 0, offRail=(distance < -1) & (abs(dy) > 3),
                   perimeter=abs(distance) < 1,
                   shadow=(distance >= 1) & (distance <= 10) & (dy > 0))
    return {name: float(difference[mask].mean()) for name, mask in regions.items()}


def make_report(before, after):
    items = []
    for key in json.loads((after/'summary.json').read_text()):
        entry = dict(key=key)
        for stage, folder in [('before', before), ('after', after)]:
            metrics = json.loads((folder/key/'metrics.json').read_text())
            native = metrics['reference']
            if metrics['blockers'] or (stage == 'after' and entry['reference'] != native):
                raise ValueError(f'Incompatible conditions for {key}')
            entry['reference'] = native
            file = root/native['metadata']['source']
            shot = folder/(key+'.png')
            entry['original'] = png(file, native['sha256'])
            entry[stage] = png(shot, metrics['candidate']['sha256'])
            scores = {k: metrics[k] for k in ('status', 'mae', 'ssim', 'edge_max_px')}
            center = {'min': 90, 'held': 160, 'max': 230}.get(file.stem)
            if center is not None:
                scores.update(diagnostics(file, shot, center))
            entry[stage+'Scores'] = scores
        entry['heatmap'] = png(after/key/'heatmap.png')
        items.append(entry)
    return items


PAGE = """<!doctype html><meta charset="utf-8"><title>Slider optics · 25F84</title>
<style>
body{background:#18181a;color:#eee;font:15px system-ui;margin:3vw}
main{max-width:1352px;margin:auto}select,button{font:inherit;padding:.45em}
section{display:grid;grid-template-columns:repeat(auto-fit,320px);gap:20px}
figure{margin:0}div{overflow:hidden;width:320px;height:160px}
img{image-rendering:pixelated;transform-origin:0 0}p,figcaption{color:#bbb;line-height:1.6}
table{margin-top:22px;text-align:right;font-variant-numeric:tabular-nums}
td,th{padding:6px 12px;border-bottom:1px solid #444}
</style>
<main><h1>Slider optics</h1>
<select aria-label="Fixture" id="case"></select>
<button id="zoom">Show full frames</button>
<p id="info"></p><section></section><table></table>
<p>Every score uses the full 320 × 160 sRGB frame at 1×. The 5× view magnifies original
pixels for inspection. Local MAE columns supplement the full-frame scores on the three
solid held positions. The heatmap shows amplified absolute error after the change.</p></main>
<script>
const rows = DATA;
const select = document.querySelector('select'), zoom = document.querySelector('button');
for(const row of rows)select.add(new Option(row.key,row.key));
select.value='dark-held';
let magnify=true;
function update(){
 const row=rows[select.selectedIndex], m=row.reference.metadata;
 document.querySelector('#info').textContent =
  'macOS 26.5.2 · '+m.osBuild+' · '+m.appearance+' · '+m.accent+' · '+m.state+' · '+(100*m.value).toFixed(1)+'%';
 const x=Math.floor(90+140*m.value)+.5;
 const section=document.querySelector('section');
 section.replaceChildren();
 for(const [name,label] of [['original','NSSlider'],['before','Vulkan before'],['after','Vulkan after'],['heatmap','Difference from NSSlider']]){
   const fig=document.createElement('figure');
   fig.innerHTML='<figcaption>'+label+'</figcaption><div><img></div>';
   let img=fig.querySelector('img'); img.src=row[name]; img.alt=label;
   if(magnify)img.style.transform='translate('+(160-5*x)+'px,-335px) scale(5)';
   section.appendChild(fig);
 }
 const table=document.querySelector('table');
 table.replaceChildren();
 for(const obj of [{stage:'Run',status:'Gates',mae:'MAE',ssim:'SSIM',edge_max_px:'Edge px',
 thumb:'Thumb',offRail:'Off rail',perimeter:'Rim',shadow:'Shadow'},
 {stage:'Before',...row.beforeScores},{stage:'After',...row.afterScores}]){
   const tr=table.insertRow();
   for(const key in obj)tr.insertCell().textContent=typeof obj[key]==='number'?obj[key].toFixed(key==='ssim'?6:3):obj[key];
 }
 zoom.textContent=magnify?'Show full frames':'Inspect thumb at 5×';
}
select.onchange=update;
zoom.onclick=()=>{magnify=!magnify;update()};
update();
</script>"""


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ('before', 'after', 'output'):
        parser.add_argument(arg, type=Path)
    args = parser.parse_args()
    rows = make_report(args.before, args.after)
    for stage in ['before', 'after']:
        scores = [r[stage+'Scores'] for r in rows]
        for k in ['mae', 'ssim', 'edge_max_px', 'thumb', 'offRail', 'perimeter', 'shadow']:
            values = [s[k] for s in scores if k in s]
            print(stage, k, len(values), np.mean(values), min(values), max(values))
    args.output.write_text(PAGE.replace('DATA', json.dumps(rows).replace('<', r'\u003c')))
