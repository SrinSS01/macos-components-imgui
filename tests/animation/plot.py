#!/usr/bin/env python3
"""Plot measured GPU pixels and raw native positions, with no curve fitting."""
import json
import math
from pathlib import Path

HERE = Path(__file__).resolve().parent
data = json.loads((HERE / 'switch-60.json').read_text())
reference = data['samples']
candidate = data['candidate_samples']


def position(t):
    for a, b in zip(candidate, candidate[1:]):
        if a['seconds'] <= t <= b['seconds']:
            f = (t - a['seconds']) / (b['seconds'] - a['seconds'])
            return tuple(a[k] + f*(b[k] - a[k]) for k in ('x_px', 'y_px'))
    raise ValueError('No time coverage')


errors = [(s['seconds'], math.dist(position(s['seconds']), (s['x_px'], s['y_px'])))
          for s in reference if s['seconds'] >= 0]
assert abs(max(d for _, d in errors) - data['comparison']['peak_px']) < 1e-9
start = min(-.3, reference[0]['seconds'], candidate[0]['seconds'])
end = max(.85, reference[-1]['seconds'], candidate[-1]['seconds'])
max_error = max(2, math.ceil(max(d for _, d in errors)))


def x(t):
    return 70 + 762*(t-start)/(end-start)


def y(px):
    return 98 + (171-px)*8


def residual(px):
    return 435 - px*100/max_error


svg = ['<svg xmlns="http://www.w3.org/2000/svg" width="860" height="500" viewBox="0 0 860 500">',
       '<title>Switch thumb center measured from native captures and Vulkan readbacks</title>',
       '<rect width="860" height="500" fill="white"/>',
       '<g font-family="system-ui,sans-serif" font-size="13" fill="#27262f">',
       '<text x="27" y="31" font-size="19" font-weight="600">Switch center in physical pixels</text>',
       '<text x="27" y="58" fill="#af2258">AppKit samples</text>',
       '<text x="178" y="58" fill="#0069c6">Vulkan readbacks at 60 Hz</text>',
       '<text x="27" y="314" font-size="16" font-weight="600">Position error at native timestamps (px)</text>']
for ms in range(-250, int(end*1000)+1, 125):
    xx = x(ms/1000)
    color = '#9595a3' if ms == 0 else '#eeeeef'
    svg.append(f'<path d="M {xx} 84 v193 M {xx} 335 v100" stroke="{color}"/>')
    svg.append(f'<text x="{xx}" y="457" text-anchor="middle">{ms}</text>')
for n in (151, 155, 160, 165, 169):
    svg.append(f'<path d="M 70 {y(n)} h762" stroke="#e3e5eb"/>')
    svg.append(f'<text x="59" y="{y(n)+4}" text-anchor="end">{n}</text>')
for n in (0, 1, max_error):
    color = '#458467' if n == 1 else '#e3e5eb'
    svg.append(f'<path d="M 70 {residual(n)} h762" stroke="{color}"/>')
    svg.append(f'<text x="59" y="{residual(n)+4}" text-anchor="end">{n}</text>')
points = ' '.join(f"{x(p['seconds']):.3f},{y(p['x_px']):.3f}" for p in candidate)
svg.append(f'<polyline points="{points}" fill="none" stroke="#0069c6" stroke-width="2.5"/>')
for p in reference:
    svg.append(f"""<circle cx="{x(p['seconds'])}" cy="{y(p['x_px'])}" r="4" fill="#af2258" stroke="white"/>""")
for seconds, d in errors:
    ink = '#af2258' if d > 1 else '#458467'
    svg.append(f'<path d="M {x(seconds)} 435 V {residual(d)}" stroke="{ink}" stroke-width="2"/>')
    svg.append(f'<circle cx="{x(seconds)}" cy="{residual(d)}" r="3" fill="{ink}"/>')
svg += ['<text x="70" y="485">Time from activation (ms)</text>',
        '<text x="832" y="485" fill="#458467" text-anchor="end">Green line at 1 px</text>',
        '</g></svg>']
(HERE / 'switch-60.svg').write_text('\n'.join(svg) + '\n')
