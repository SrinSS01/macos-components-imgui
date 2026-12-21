"""Fit a bounded step response to the measured dark thumb center and rim."""
import json
from pathlib import Path
import numpy as np
from PIL import Image
from scipy.optimize import least_squares

root = Path(__file__).resolve().parents[2]
def fit(name):
    folder = root / 'reference/measurements/held' / (name+'-dark')
    m = json.loads((folder/'frames.json').read_text())
    t0 = m['events'][0]['time']
    samples = []
    for i, time in enumerate(m['timestamps']):
        if time >= m['events'][1]['time']:
            break
        with Image.open(folder/f'{i:04}.png') as im:
            a = np.array(im.convert('RGB')).astype(float)
        # 1x centerline and left contour. Exclude the broad shadow from the contour.
        if name == 'toggle':
            v = np.nonzero(abs(a[80]-a[0,0]).max(axis=1)>20)[0][0]
        else:
            v = a[80,160,1]
        samples.append((time-t0,v))
    t, v = np.array(samples).T
    response = (v-v[0])/(v[-1]-v[0])
    def residual(params):
        w, d, offset = params
        u = w*np.maximum(t-offset,0)
        b = np.sqrt(1-d*d)
        x = 1-np.exp(-d*u)*(np.cos(b*u)+d/b*np.sin(b*u))
        return np.clip(x,0,1)-response
    p = least_squares(residual,[18,.75,.02],bounds=([1,.1,0],[150,.999,.12]))
    return dict(omega=p.x[0],damping=p.x[1],onsetSeconds=p.x[2],
                rmsFraction=float(np.mean(p.fun**2)**.5),samples=len(v))


def halo(name, dark):
    slider = name == 'slider'
    key = name + ('-dark' if dark else '-light')
    folder = root / 'reference/measurements/held' / key
    with Image.open(folder/('0027.png' if slider else '0014.png')) as im:
        a = np.array(im.convert('RGB')).astype(float)
    y, x = np.indices(a.shape[:2]) + .5
    x -= 160.5 if slider else 151
    y -= 80
    radius = 10 if slider else 15
    dx = np.maximum(np.abs(x) - (2.5 if slider else 10), 0)
    # Fit the exterior pixels only. Skip the rail, lens and one-pixel rim.
    domain = (np.abs(y) > (3 if slider else 12)) & (np.hypot(dx,y) > radius+1.5)
    dx, y = dx[domain], y[domain]
    pixel = a[domain] - a[0,0]
    def residual(params):
        offset, width = params[:2]
        d = np.hypot(dx, y-offset)-radius
        return (params[2:]/(1+np.exp(d[:,None]/width)) - pixel).ravel()
    p = least_squares(residual,[7,3.5,0,0,0],bounds=([0,1,-64,-64,-64],[15,10,64,64,64]))
    return dict(offset=p.x[0],width=p.x[1],rgb=p.x[2:].tolist())

if __name__ == '__main__':
    print(json.dumps({k:dict(fit(k),darkHalo=halo(k,True),lightHalo=halo(k,False))
                      for k in ['slider','toggle']},indent=2))
