"""Fit the raised NSSlider penumbra from the solid, empty-rail controls.

The empty rail isolates the ambient lobe from local progress illumination.
The fit domain excludes the rail and antialiasing fringe. Acceptance metrics
in tests/visual/slider_lens.py always cover the entire frame.
"""
from pathlib import Path
import json
import numpy as np
from PIL import Image
from scipy.optimize import least_squares

root = Path(__file__).resolve().parents[2]/'reference/measurements/slider-lens'


def fit(folder):
    meta = json.loads((folder/'shots.json').read_text())
    assert meta['scale'] == 1 and meta['frame'] == [80, 72, 160, 16]
    assert '25F84' in meta['os']
    with Image.open(folder/'min.png') as im:
        a = np.array(im.convert('RGB'), dtype=float)
    y, x = np.mgrid[0:160, 0:320]
    dx = np.maximum(0, abs(x-90)-2.5)
    dy = y+.5-80
    distance = np.hypot(dx, dy)
    mask = (dy > 4) & (distance > 11) & (distance < 27)

    def residual(p):
        d = np.hypot(dx[mask], dy[mask]-p[0])-10
        predicted = p[2:]/(1+np.exp(d[:, None]/p[1]))
        return (a[mask]-a[0,0]-predicted).ravel()

    fit = least_squares(residual, [7, 3, 0, 0, 0])
    if not fit.success:
        raise RuntimeError(fit.message)
    with Image.open(folder/'held.png') as im:
        rail = np.array(im.getpixel((100, 80))[:3])/255
    return fit.x, rail


if __name__ == '__main__':
    for mode in ['dark', 'light']:
        pink, p = fit(root/mode)
        blue, b = fit(root/('blue-'+mode))
        print(mode, 'offset, width, RGB amplitudes', pink, blue)
        delta = p-b
        gain = (pink[2]-blue[2])/delta[0]
        correction = (pink[2:]-blue[2:]-gain*delta)/(delta[2]-delta[0])
        base = pink[2:]-gain*p-correction*(p[2]-p[0])
        print('mean offset and width', (pink[:2]+blue[:2])/2)
        print('ambient intercept', base, 'gain', gain, 'blue-red correction', correction)
