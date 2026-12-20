#!/usr/bin/env python3
"""Compare a pair of controlled, opaque 8-bit PNG captures without registration."""
import argparse
import hashlib
import io
import json
import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageCms
from scipy.ndimage import distance_transform_edt
from skimage.color import deltaE_ciede2000, rgb2lab
from skimage.feature import canny
from skimage.metrics import structural_similarity


def load(path):
    raw = path.read_bytes()
    if len(raw) < 25 or raw[:8] != b'\x89PNG\r\n\x1a\n' or raw[24] != 8:
        raise ValueError(f'{path}: expected 8-bit PNG')
    meta_file = path.with_suffix('.json')
    meta = json.loads(meta_file.read_text()) if meta_file.exists() else {}
    if not isinstance(meta, dict):
        raise ValueError(f'{path}: sidecar must be an object')
    with Image.open(io.BytesIO(raw)) as image:
        if image.mode not in ('RGB', 'RGBA'):
            raise ValueError(f'{path}: RGB or RGBA required')
        if image.convert('RGBA').getchannel('A').getextrema() != (255, 255):
            raise ValueError(f'{path}: capture on a known opaque background')
        rgb = image.convert('RGB')
        icc = image.info.get('icc_profile')
        if icc:
            src = ImageCms.ImageCmsProfile(io.BytesIO(icc))
            rgb = ImageCms.profileToProfile(rgb, src, ImageCms.createProfile('sRGB'),
                                             renderingIntent=ImageCms.Intent.RELATIVE_COLORIMETRIC)
            profile = ImageCms.getProfileName(src).strip()
        elif 'srgb' in image.info:
            profile = 'sRGB'
        elif 'gamma' in image.info or 'chromaticity' in image.info:
            raise ValueError(f'{path}: supply sRGB chunk or ICC profile')
        else:
            profile = 'sRGB (declared)' if meta.get('colorSpace') == 'sRGB' else 'untagged assumed sRGB'
    return np.asarray(rgb), meta, dict(file=path.name, sha256=hashlib.sha256(raw).hexdigest(),
                                      profile=profile, metadata=meta)


def edges(image):
    # Include chromatic edges even when luminance happens to be equal.
    return np.logical_or.reduce([canny(ch, sigma=1, low_threshold=.05,
                                       high_threshold=.1, mode='reflect')
                                 for ch in image.transpose(2, 0, 1)])


def edge_errors(a, b):
    ea, eb = edges(a), edges(b)
    if not ea.any() and not eb.any():
        return 0., 0.
    if not ea.any() or not eb.any():
        return None, None
    distances = np.r_[distance_transform_edt(~ea)[eb], distance_transform_edt(~eb)[ea]]
    return float(distances.max()), float(np.percentile(distances, 95))


def measure(a, b):
    if a.shape != b.shape:
        raise ValueError(f'physical raster mismatch {a.shape} vs {b.shape}, resizing is forbidden')
    diff = np.abs(a.astype(np.int16) - b.astype(np.int16)).astype(np.uint8)
    a, b = a / 255., b / 255.
    _, similarity = structural_similarity(a, b, data_range=1., gaussian_weights=True,
                                          sigma=1.5, use_sample_covariance=False,
                                          channel_axis=-1, full=True)
    delta = deltaE_ciede2000(rgb2lab(a), rgb2lab(b))
    edge, p95 = edge_errors(a, b)
    return dict(width=a.shape[1], height=a.shape[0], changed_pixels=int(diff.any(axis=2).sum()),
                absolute_sum=int(diff.sum()), mae=float(diff.mean()), max_abs=int(diff.max()),
                ssim=float(similarity.mean()), delta_e_2000_median=float(np.median(delta)),
                delta_e_2000_mean=float(delta.mean()), delta_e_2000_p95=float(np.percentile(delta, 95)),
                delta_e_2000_max=float(delta.max()), edge_max_px=edge, edge_p95_px=p95), diff


def finite(x):
    return type(x) in (int, float) and math.isfinite(x)


def conditions(r, c, m):
    reasons = []
    if not r.get('osBuild') or r.get('osBuild') != c.get('targetBuild'):
        reasons.append('missing or different target build')
    for k in ['component', 'state', 'appearance', 'scale', 'width', 'height', 'background', 'controlSize', 'active']:
        if r.get(k) is None or r.get(k) != c.get(k):
            reasons.append('missing or mismatched ' + k)
    m['unrecorded_conditions'] = [k for k in ('accent','increaseContrast','reduceTransparency','reduceMotion','locale')
                                  if r.get(k) is None or c.get(k) is None]
    if r.get('locale') and c.get('locale') and r['locale'] != c['locale']:
        reasons.append('different locale')
    for k in ['accent', 'increaseContrast', 'reduceMotion',
              'reduceTransparency', 'accessibility', 'label', 'value', 'size', 'windowActive',
              'frontFrame', 'frontRadius', 'photoViewport']:
        if r.get(k) != c.get(k):
            reasons.append('different or missing ' + k)
    for name, data in [('reference', r), ('candidate', c)]:
        if data.get('width') != m['width'] or data.get('height') != m['height']:
            reasons.append(name + ' raster dimensions inconsistent with metadata')
        if m[name]['profile'].startswith('untagged'):
            reasons.append(name + ' does not declare sRGB')
    scale = r.get('scale')
    m.update(frame_max_px=None, baseline_error_px=None)
    if not finite(scale) or scale <= 0 or not finite(c.get('scale')) or c['scale'] <= 0:
        reasons.append('invalid scale')
        return reasons
    if all(isinstance(o.get('frame'), list) and len(o['frame']) == 4
           and all(map(finite, o['frame'])) and min(o['frame'][2:]) > 0 for o in (r, c)):
        def bounds(o):
            x, y, w, h = o['frame']
            return np.array([x, y, x + w, y + h, w, h]) * o['scale']
        for data in (r,c):
            x,y,w,h = data['frame']
            if min(x,y) < 0 or (x+w)*data['scale'] > m['width'] or (y+h)*data['scale'] > m['height']:
                reasons.append('declared frame extends beyond captured area')
        m['frame_max_px'] = float(np.max(np.abs(bounds(r) - bounds(c))))
    else:
        reasons.append('missing or invalid frame')
    if finite(r.get('baseline')) and finite(c.get('baseline')) and finite(c.get('scale')):
        m['baseline_error_px'] = abs(r['baseline'] * scale - c['baseline'] * c['scale'])
    elif r.get('component') not in ('glass', 'toggle', 'slider', 'switch', 'progress', 'spinner', 'stepper', 'color', 'disclosure', 'separator', 'swiftGlass', 'level'):
        reasons.append('text baseline unavailable')
    return reasons


def compare(reference, candidate, output):
    protected = {p.resolve() for f in (reference,candidate) for p in (f,f.with_suffix('.json'))}
    if any((output / name).resolve() in protected
           for name in ('absolute.png','heatmap.png','overlay.png','metrics.json')):
        raise ValueError('report would overwrite an input')
    a, r, ref = load(reference)
    b, c, cand = load(candidate)
    m, diff = measure(a, b)
    m.update(reference=ref, candidate=cand)
    blockers = conditions(r, c, m)
    gates = {'ssim': m['ssim'] >= .99, 'delta_e': m['delta_e_2000_median'] <= 1}
    for k in ('frame_max_px', 'edge_max_px', 'baseline_error_px'):
        if k != 'baseline_error_px' or m[k] is not None:
            gates[k] = m[k] is not None and m[k] <= 1
    status = 'validation pending' if blockers else 'outside tolerance'
    if not blockers and all(gates.values()):
        status = 'within static tolerance' if m['changed_pixels'] else 'identical normalized pixels'
    m.update(blockers=blockers, gates=gates, status=status)
    output.mkdir(exist_ok=True, parents=True)
    Image.fromarray(diff).save(output / 'absolute.png')
    intensity = diff.max(axis=2).astype(int)
    heat = np.clip(np.stack([intensity*4, intensity*4-128, intensity*2-192], axis=-1), 0, 255)
    Image.fromarray(heat.astype(np.uint8)).save(output / 'heatmap.png')
    Image.fromarray(((a.astype(int) + b + 1) // 2).astype(np.uint8)).save(output / 'overlay.png')
    (output / 'metrics.json').write_text(json.dumps(m, indent=2, allow_nan=False) + '\n')
    return m


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('reference', 'candidate', 'output'):
        parser.add_argument(name, type=Path)
    parser.add_argument('--gate', action='store_true', help='exit 1 on missing evidence or failing metrics')
    args = parser.parse_args()
    result = compare(args.reference, args.candidate, args.output)
    print(json.dumps({k:v for k,v in result.items() if k not in ('reference','candidate')}))
    if args.gate and (result['blockers'] or not all(result['gates'].values())):
        raise SystemExit(1)
