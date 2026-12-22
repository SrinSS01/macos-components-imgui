"""Fit an inward capsule warp to dark and light held bar probes at 1x.

Subtract the solid capture so the fit mostly sees displaced registration bars.
Use the two drag captures and the full frame for independent regression.
"""
from pathlib import Path
import numpy as np
from PIL import Image
from scipy.optimize import least_squares
from scipy.ndimage import map_coordinates

root = Path(__file__).resolve().parents[2] / 'reference/measurements/slider-lens'
y,x = np.mgrid[70:90,148:173]
dx,dy = x-160, y-79.5
dx = dx - np.clip(dx,-2.5,2.5)
r = np.hypot(dx,dy)
use = r<=9.65
nx,ny = dx[use]/r[use],dy[use]/r[use]
rad = r[use]/10
yy,xx = np.mgrid[:160,:320]
inputs,targets = [],[]
for mode in ('dark','light'):
    def image(key):
        return np.array(Image.open(root/mode/(key+'.png')),dtype=float)[:,:,1]
    for name in ('horizontal','vertical','horizontal-shift','vertical-shift'):
        reference = (image(name)-image('held'))[y[use],x[use]]
        bars = ((xx if name.startswith('vertical') else yy) + (4 if name.endswith('shift') else 0))//8
        delta = np.where(bars%2,223.,32.)-(44 if mode=='dark' else 238)
        rail = (yy>=77)&(yy<83)
        delta[rail] *= np.where(xx[rail]<160,0,.9)
        inputs.append(delta)
        targets.append(reference)
inputs = np.stack(inputs)
targets = np.stack(targets)
def residual(params):
    height, exponent, gain, rolloff = params
    distance = height*rad**exponent
    u,v = x[use]-nx*distance,y[use]-ny*distance
    sample = np.array([map_coordinates(i,[v,u],order=1) for i in inputs])
    return (sample * (gain-rolloff*rad**4)-targets).ravel()
for start in (3,6,9):
    fit=least_squares(residual,[start,6,.9,.1],bounds=([0,1,0,0],[12,24,1,.9]),
                      loss='soft_l1',f_scale=20)
    print('distance, exponent, gain, falloff',fit.x,'cost',fit.cost)

# Solve neutral transmission (slope plus veil) and the lightness shift
# of the saturated rail from the center, away from the curved rim.
for mode in ('dark','light'):
    sources, measured, offsets = [], [], []
    for name in ('held','horizontal','vertical','horizontal-shift','vertical-shift'):
        a = np.array(Image.open(root/mode/(name+'.png')),dtype=float)[:,:,:3]
        for i in range(155,166):
            for j in range(74,86):
                if np.hypot(max(abs(i-160)-2.5,0),j-79.5)>6:
                    continue
                # Sample the same phase of the outside pattern (48 = 3 periods).
                src = a[j,i+(-48 if i<160 else 48)]
                if src.max()-src.min()>50:
                    offsets.append(a[j,i]-src)
                else:
                    measured.append(a[j,i].mean())
                    sources.append(src.mean())
    print(mode, 'slope, veil (bytes)',np.polyfit(sources,measured,1),
          'rail shift (bytes)',np.median(offsets,axis=0))
