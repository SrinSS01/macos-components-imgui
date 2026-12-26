"""Fit the visible upper left edge of the user-supplied TV volume crop.

The top-left region excludes the rail. The complete 106 x 58 comparison,
including both edges, rail and thumb, lives in tests/visual/tv_volume.py.
"""
from pathlib import Path

import numpy as np
from PIL import Image
from scipy.optimize import least_squares

root = Path(__file__).resolve().parents[2]
image = root / 'reference/measurements/player/tv/volume.png'
target = np.asarray(Image.open(image).convert('RGB'), dtype=float)[:24, :40, 0]
y, x = np.mgrid[:24, :40] + .5


def residual(params):
    width, power, lip_power, fringe_power = params
    # Capsule origin (-6,15), half-height 17. The cap may extend beyond
    # the horizontal radius of an ordinary circular arc.
    dx = np.maximum(0, (width - 6 - x) / width)
    dy = (32 - y) / 17
    d = ((dx ** power + dy ** power) ** (1 / power) - 1) * 17
    lip = np.clip(d + 1.5, 0, 1) ** lip_power
    srgb = (80 + 32 * lip + 2 * np.clip(d + 2.5, 0, 1)) / 255
    coverage = np.clip(.5 - d, 0, 1) ** fringe_power
    linear = ((srgb + .055) / 1.055) ** 2.4 * coverage
    predicted = np.where(linear < .0031308, linear * 12.92,
                         1.055 * linear ** (1 / 2.4) - .055)
    return (255 * predicted - target).ravel()


if __name__ == '__main__':
    result = least_squares(residual, [22, 2.35, 1., 1.],
                           bounds=([15, 1.5, .5, .4], [40, 4, 6, 3]))
    print('Cap aspect, exponent, lip power, coverage power',
          result.x[0] / 17, *result.x[1:])
