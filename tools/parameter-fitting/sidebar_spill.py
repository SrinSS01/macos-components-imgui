"""Fit the native overlay's low-frequency response and direct color transfer."""
from pathlib import Path

import numpy as np
from PIL import Image
from scipy.optimize import least_squares
from scipy.special import ndtr

root = Path(__file__).resolve().parents[2] / 'reference/measurements/sidebar/spill'
Y = np.array([.2126, .7152, .0722])


def read(path):
    return np.asarray(Image.open(path).convert('RGB'), dtype=float)


def fit(look):
    folder = root / ('iso-' + look)
    base = read(folder / 'neutral.png')
    # The native source list ends at y=196. Sample unobstructed material.
    area = np.s_[220:730:8, 14:225:5]
    y, x = np.mgrid[area]
    ambient, direct, colors = [], [], []
    for path in sorted(folder.glob('color*-28.png')):
        image = read(path)
        ambient.append((image - base)[area])
        colors.append(image[480, 320])
        direct.append(read(folder / (path.stem[:-2] + '-176.png'))[480, 120])
    signal = np.array(colors) - base[480, 320]
    luma = (signal @ Y)[:, None]
    chroma = signal - luma

    def model(gain, saturation):
        return gain * luma + saturation * chroma

    def transmission(params):
        pixels = np.clip(base[480, 120] + model(*params), 0, 255)
        return (pixels - direct).ravel()

    def spill(params):
        gain, saturation, falloff, exponent, sigma = params
        vertical = ndtr((536 - y) / sigma) - ndtr((424 - y) / sigma)
        horizontal = np.exp(-((226 - x) / falloff) ** exponent)
        pixels = base[area] + (vertical * horizontal)[..., None] * model(gain, saturation)[:, None, None]
        return (np.clip(pixels, 0, 255) - base[area] - ambient).ravel()

    print(look, 'direct gain and saturation', least_squares(transmission, [.24, .4]).x)
    print('spill gain, saturation, falloff, exponent, sigma',
          least_squares(spill, [.1, .23, 123, 1, 150], bounds=(0, np.inf)).x)
    for gap in [0, 12, 28, 48, 96]:
        scene = root / look
        rgb = read(scene / f'gap{gap}.png') - read(scene / 'neutral.png')
        print('gap', gap, 'red response at x=128,208', rgb[316, [128, 208], 0])


for appearance in ['dark', 'light']:
    fit(appearance)
