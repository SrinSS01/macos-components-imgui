#!/usr/bin/env python3
"""Fit the transfer function at the centers of the black and white chart columns."""
import sys
from pathlib import Path

import numpy as np
from scipy.optimize import least_squares

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tests/visual'))
from scroll_edge import chart, native, reference

# Row zero of the window is the top frame. Row 108 has returned to the input.
y = np.arange(chart[1], 108) + .5 - 80
for look in ('dark', 'light'):
    pixels = reference(native / look / 'offset128.png')
    for x, end in [(406, 0), (478, 255)]:
        sample = pixels[:len(y), x - chart[0], 0].astype(float)
        if np.all(sample == end):
            print(look, end, 'constant')
            continue

        def error(params):
            full, center, width, skew, tail = params
            t = (y - center) / width
            transfer = .5 - .5 * np.tanh(t + t**2 * (skew + t * tail))
            return end + (full - end) * transfer - sample

        fit = least_squares(error, [sample[30], 0, 18, 0, .07],
                            bounds=([0, -6, 10, -.3, .02], [256, 6, 24, .3, .35]))
        print(look, end, 'full, center, width, skew, tail', fit.x.round(4),
              'MAE', round(abs(fit.fun).mean(), 3))
