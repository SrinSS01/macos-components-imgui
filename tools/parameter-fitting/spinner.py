#!/usr/bin/env python3
"""Recover activity-indicator cadence from 8 observed spokes at radius 11."""
from pathlib import Path
import json
from PIL import Image
import numpy as np

directory=Path(__file__).resolve().parents[2]/'reference/recordings/spinner'
meta=json.loads((directory/'frames.json').read_text())
times=np.array(meta['timestamps'])
times-=times[0]
angles=np.arange(8)*np.pi/4
colors=[]
for i in range(len(times)):
    with Image.open(directory/f'{i:04d}.png') as frame:
        image=np.array(frame.convert('RGB'))
    values=[]
    for a in angles:
        x=round(160+11*np.sin(a))
        y=round(80-11*np.cos(a))
        values.append(round(image[y-1:y+1,x-1:x+1].mean(),2))
    colors.append(values)
colors=np.array(colors)

from scipy.optimize import least_squares
def error(p):
    period, offset, low, high, fraction = p
    phase=((times[:,None]+offset)/period - np.arange(8)[None,:]/8)%1
    intensity=low+(high-low)*np.minimum(phase/fraction,(1-phase)/(1-fraction))
    return (intensity-colors).ravel()

lags = [np.mean((colors[i:]-colors[:-i])**2) for i in range(1,len(colors)//2)]
best_lag=int(np.argmin(lags))+1
period=float(np.median(times[best_lag:]-times[:-best_lag]))
fit=least_squares(error,[period,-.15,100,223,.875],
                  bounds=([.7,-.25,50,180,.72],[.9,-.05,145,240,.95]))
params = dict(zip(['period_s','phase_offset_s','low','high','fraction'],fit.x))
print(json.dumps(dict(frame_count=len(times), lag=best_lag, observed_period_s=period,
                      rms_bytes=float(np.sqrt(np.mean(fit.fun**2))),fit=params),indent=2))
