#!/usr/bin/env python3
"""Compare the full color and stripe chart under a real AppKit soft scroll edge."""
import io
import json
import subprocess
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageCms

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'tools/visual-diff'))
from compare import load, measure

# Full pattern width, starting below the one-pixel NSWindow frame. Includes
# the gutter and four unfiltered rows past the measured transition.
chart = (370, 1, 1090, 112)
native = root / 'reference/measurements/scroll-edge'
output = root / 'tests/visual/scroll-edge'
work = root / 'build/edge'


def reference(path):
    with Image.open(path) as image:
        assert image.size == (1140, 764)
        region = image.crop(chart)
        assert region.convert('RGBA').getchannel('A').getextrema() == (255, 255)
        profile = ImageCms.ImageCmsProfile(io.BytesIO(image.info['icc_profile']))
        return np.asarray(ImageCms.profileToProfile(
            region.convert('RGB'), profile, ImageCms.createProfile('sRGB'),
            renderingIntent=ImageCms.Intent.RELATIVE_COLORIMETRIC))


def toolbar_seam(executable, look):
    # Replay the real navigation capsule over New Releases. At frame 36 the
    # background directly below the capsule is clear of text at y=79 and 80.
    path = work / f'header-{look}.png'
    if executable:
        subprocess.run([executable, '--page', 'Buttons', '--click', 'Scroll Edge',
                        '--click', 'Play', '--frames', '36', '--appearance', look,
                        '--output', path], check=True)
    frame, _, _ = load(path)
    assert frame.shape == (764, 1140, 3)
    # Flat middle of the capsule, excluding its circular ends.
    band = frame[79:81, 273:306].astype(int)
    step = int(np.abs(band[1] - band[0]).max())
    Image.fromarray(frame[3:99, 235:489]).save(output / f'header-{look}.png')
    return step


def canvas_seam(executable, look):
    # Replay Violet Resonance under the toolbar at the reported scroll position.
    # The 150 x 68 patch between title and genre is clear of ink and shadows,
    # spanning the entire fade from inside the header into the document.
    path = work / f'canvas-{look}.png'
    if executable:
        subprocess.run([executable, '--page', 'Scroll Edge', '--click', 'Play',
                        '--frames', '323', '--appearance', look, '--output', path], check=True)
    frame, _, _ = load(path)
    assert frame.shape == (764, 1140, 3)
    Image.fromarray(frame[28:140, 404:787]).save(output / f'canvas-{look}.png')
    paper = [28, 28, 30] if look == 'dark' else [246, 246, 248]
    return int(np.abs(frame[42:110, 550:700].astype(int) - paper).max())


def replay(executable):
    work.mkdir(parents=True, exist_ok=True)
    output.mkdir(parents=True, exist_ok=True)
    results = {}
    seams = {}
    canvas = {}
    for look in ('dark', 'light'):
        seams[look] = toolbar_seam(executable, look)
        canvas[look] = canvas_seam(executable, look)
        conditions = json.loads((native / look / 'measurements.json').read_text())
        assert conditions['appearance'] == look and conditions['key']
        assert conditions['scale'] == 1 and conditions['origin'] == -80
        assert conditions['detailX'] == 226 and conditions['detailWidth'] == 914
        for offset in (0, 1, 2, 4, 8, 12, 32, 52, 128):
            name = f'{look}-{offset}'
            assert conditions[f'offset{offset}'] == offset - 80
            a = reference(native / look / f'offset{offset}.png')
            candidate = work / f'{name}.png'
            if executable:
                subprocess.run([executable, '--appearance', look, '--scroll-edge-offset',
                                str(offset), '--frames', '3', '--output', candidate], check=True)
            frame, _, _ = load(candidate)
            assert frame.shape == (764, 1140, 3)
            x, y, right, bottom = chart
            b = frame[y:bottom, x:right]
            metrics, diff = measure(a, b)
            print(name, 'MAE %.3f SSIM %.4f' % (metrics['mae'], metrics['ssim']))
            metrics['within_chart_tolerance'] = (
                metrics['ssim'] >= .99 and metrics['delta_e_2000_median'] <= 1
                and metrics['edge_max_px'] is not None and metrics['edge_max_px'] <= 1)
            results[name] = metrics
            if offset == 128:
                amplified = np.minimum(diff.astype(int) * 8, 255).astype('uint8')
                Image.fromarray(np.vstack((a, b, amplified))).save(output / f'{look}.png')
    passed = sum(row['within_chart_tolerance'] for row in results.values())
    report = dict(chart_xyxy=chart, cases=results, within_chart_tolerance=passed,
                  toolbar_max_channel_step=seams, canvas_max_channel_error=canvas)
    print(f'{passed} of {len(results)} charts within tolerance')
    (output / 'metrics.json').write_text(json.dumps(report, indent=2, allow_nan=False) + '\n')

    if any(canvas.values()):
        raise SystemExit(f'Flat document canvas changed across the scroll edge: {canvas}')
    if max(seams.values()) > 1:
        raise SystemExit(f'Unexpected brightness step below toolbar: {seams}')
    if '--require-tolerance' in sys.argv and passed != len(results):
        raise SystemExit(1)


if __name__ == '__main__':
    replay(None if '--reuse' in sys.argv else root / 'build/showcase')
