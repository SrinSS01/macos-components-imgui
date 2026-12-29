"""Recompute the 1x empirical profiles used by the dialog material."""
from pathlib import Path
import sys

import numpy as np
from scipy.ndimage import gaussian_filter1d
from scipy.optimize import least_squares

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parents[2] / 'tools/visual-diff'))
from compare import load


def fit(look):
    dark = look == 'dark'
    frames = [load(here / f'{scene}-{look}-scene.png')[0].astype(float)
              for scene in ('ramp', 'solid', 'pattern')]
    # Top corners, stopping before the first glyph. Compare the composited
    # code values including both strokes. The radius describes apparent coverage.
    panel = frames[1][79:249, 110:370, 1]
    corners = (panel[:22, :52] + panel[:22, ::-1][:, :52]) / 2
    y, x = np.mgrid[:22, :52] + .5

    def clip(v):
        return np.clip(v, 0, 1)

    def residual(params):
        r, n = params
        d = (np.maximum(0, r-x)**n + np.maximum(0, r-y)**n)**(1/n) - r
        w = clip(.5-d)
        outside = 25*(1-clip(1.5-d)) if dark else 120*(1-.15*clip(1.5-d))
        inside = (27+74*clip(1.5+d) if dark else
                  220+20*clip(1.5+d)+4*clip(2.5+d)*clip(-d-.5))
        return ((1-w)*outside+w*inside-corners).ravel()

    profile = least_squares(residual, [35, 2.8], bounds=([10, 1.5], [85, 6]))
    print(look, 'rim radius and exponent', profile.x)
    # Band samples above shadow and below/above text. Two Gaussian scales
    # approximate the small shader footprint and the coarse 3x3 mip gather.
    src = np.stack([a[18] for a in frames])
    dst = np.vstack([a[[94, 195], 120:360].mean(0) for a in frames])
    core = gaussian_filter1d(src, 5.25, axis=1)
    wide = gaussian_filter1d(src, 40, axis=1)
    c = (.74*core + .26*wide)[:, 120:360].reshape(-1, 3)
    design = np.c_[c, np.ptp(c, axis=1), np.ones(len(c))]
    coefficients = np.linalg.lstsq(design, dst, rcond=None)[0]
    print('R, G, B, range, bias', coefficients.round(5), sep='\n')
    print('mean absolute residual', abs(design @ coefficients - dst).mean(0))


if __name__ == '__main__':
    for appearance in ('dark', 'light'):
        fit(appearance)
