#!/usr/bin/env python3
"""Compare simulated MacUI spring positions against raw AppKit sample timestamps."""
import json
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT/'tools/parameter-fitting'))
from switch_motion import extract, motion_error

def main(path):
    metadata, t, p, samples = extract(ROOT/'reference/recordings/toggle')
    data = np.loadtxt(path,delimiter=',')
    result = dict(component='toggle',osBuild=metadata['osBuild'],source='model only, zero added latency',
                  omega=13.578925,damping=.724469,cadences={})
    for fps in (30,60,120,0):
        trace = data[data[:,0] == fps,1:]
        metrics = motion_error(t,p,trace[:,0],trace[:,1:])
        key = str(fps) if fps else 'variable'
        print(key, metrics)
        result['cadences'][key] = dict(metrics=metrics, trajectory_s_x_y=trace.tolist())
    out = path.with_suffix('.json')
    out.write_text(json.dumps(result,indent=2,allow_nan=False)+'\n')
    plot(out.with_suffix('.svg'),t,p,result)


def plot(path,t,p,result):
    # Show all native observations, including pre-trigger samples.
    left,top=56,76
    def px(s): return left+(s+.30)*550
    def py(y): return top+(172-y)*11
    svg=['<svg xmlns="http://www.w3.org/2000/svg" width="800" height="390" viewBox="0 0 800 390">',
         '<rect width="800" height="390" fill="white"/>',
         '<g font-family="system-ui,sans-serif" font-size="13" fill="#212530">',
         '<text x="28" y="29" font-size="18" font-weight="600">Switch thumb position after activation</text>',
         '<text x="28" y="53" fill="#aa2d70">AppKit · 28 samples</text>',
         '<text x="203" y="53" fill="#0365bb">C++ spring · 60 Hz · zero added latency</text>']
    for x in (-.25,0,.125,.25,.375,.5,.625,.75,.875,1):
        color='#7c828f' if not x else '#e9ecf0'
        svg.append(f'<path stroke="{color}" d="M{px(x)} {top} v248"/>')
        svg.append(f'<text x="{px(x)}" y="344" text-anchor="middle">{x*1000:.0f}</text>')
    for y in (151,155,160,165,169):
        svg.append(f'<path stroke="#e9ecf0" d="M{left} {py(y)} h715"/>')
        svg.append(f'<text x="43" y="{py(y)+5}" text-anchor="end">{y}</text>')
    svg.append('<text x="56" y="373">Time from trigger (ms) · Horizontal position in physical pixels</text>')
    path_points = ' '.join(f'{px(x):.2f},{py(y):.2f}' for x,y,_ in result['cadences']['60']['trajectory_s_x_y'])
    svg.append(f'<polyline fill="none" stroke="#0365bb" stroke-width="2.4" points="{path_points}"/>')
    for ts,(x,_) in zip(t,p):
        svg.append(f'<circle cx="{px(ts):.2f}" cy="{py(x):.2f}" r="3.8" stroke="white" fill="#aa2d70"/>')
    svg.append('</g></svg>')
    path.write_text('\n'.join(svg)+'\n')


if __name__ == '__main__':
    main(Path(sys.argv[1]))
