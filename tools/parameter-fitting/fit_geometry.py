#!/usr/bin/env python3
"""Fit observable corner coverage and shadow attenuation on the 25F84 1x fixture."""
from pathlib import Path
import json
import numpy as np
from PIL import Image
from scipy.optimize import least_squares

ROOT = Path(__file__).resolve().parents[2]


def sample(name):
    root = ROOT / 'reference/screenshots'
    meta = json.loads((root / (name + '.json')).read_text())
    if (meta['osBuild'], meta['scale'], meta['appearance'], meta['background']) != ('25F84', 1, 'light', '#eeeeee'):
        raise ValueError('only the original light 1x probe is supported')
    return np.array(Image.open(root / (name + '.png')), dtype=float), meta['frame']


def corner(name):
    img, (x, y, _, _) = sample(name)
    # No glyph coverage in this 9 × 9 corner. Pixel values are sRGB bytes.
    obs = img[y:y+9, x:x+9, 0]
    coverage = (238 - obs) / 18
    grid = (np.arange(9 * 128) + .5) / 128

    def error(params):
        r, n = params
        limit = r * (1 - (1 - grid / r).clip(min=0)**n)**(1/n)
        covered = (np.arange(1,10)[:, None] - (r - limit)).clip(0, 1)
        return (covered.reshape(9, 9, 128).mean(2) - coverage).ravel()

    fit = least_squares(error, [7, 2.5], bounds=([1,1.5], [12,5]))
    circular = least_squares(lambda p: error([p[0], 2]), [6], bounds=(1,12))
    return dict(radius=fit.x[0], exponent=fit.x[1],
                rms_coverage=float(np.mean(fit.fun**2)**.5), circular_radius=circular.x[0],
                circular_rms=float(np.mean(circular.fun**2)**.5))


def shadow():
    img, (x, y, w, h) = sample('toggle')
    yy, xx = np.indices(img.shape[:2])
    exterior = (yy < y) | (yy >= y+h) | (xx < x) | (xx >= x+w)
    target = 238 - img[exterior, :3].mean(1)
    u, v = xx[exterior]+.5, yy[exterior]+.5

    def err(p):
        x0,y0,peak,sx,sy = p
        return peak * np.exp(-.5 * (((u-x0)/sx)**2 + ((v-y0)/sy)**2)) - target
    fit = least_squares(err, [x+w*.67,y+h*.5,12,15,15])
    return dict(zip(('x','y','peak_attenuation','sigma_x','sigma_y'),fit.x),
                exterior_rmse=float(np.mean(fit.fun**2)**.5))


if __name__ == '__main__':
    print(json.dumps(dict(button=corner('button'), menu=corner('menu'), shadow=shadow()), indent=2))
