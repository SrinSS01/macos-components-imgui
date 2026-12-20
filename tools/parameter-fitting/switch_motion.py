#!/usr/bin/env python3
"""Extract a light-mode NSSwitch trajectory from a timestamped native or Vulkan take."""
import argparse
import hashlib
import json
from pathlib import Path

import numpy as np
from PIL import Image
from scipy.optimize import least_squares


def extract(directory):
    metadata = json.loads((directory / 'frames.json').read_text())
    if (metadata['component'], metadata['appearance'], metadata['state']) != ('toggle', 'light', 'off-to-on'):
        raise ValueError('only light off-to-on NSSwitch recordings supported')
    t = np.asarray(metadata['timestamps']) - metadata['triggerTime']
    if len(t) < 6 or not np.all(np.isfinite(t)) or np.any(np.diff(t) <= 0) or t[0] >= 0 or t[-1] <= 0:
        raise ValueError('need increasing timestamps, pre-trigger and post-trigger frames')
    scale = metadata['scale']
    x, y, w, h = [round(p * scale) for p in metadata['frame']]
    if x < 0 or y < 0 or x+w > metadata['width'] or y+h > metadata['height']:
        raise ValueError('invalid track bounds')
    rows = []
    for i, ts in enumerate(t):
        path = directory / f'{i:04d}.png'
        with Image.open(path) as image:
            if image.size != (metadata['width'], metadata['height']):
                raise ValueError('size mismatch')
            rgb = np.asarray(image.convert('RGB'))
        # This is a feature detector, independent of the full-frame static comparison.
        dy, dx = np.where(rgb[y:y+h, x:x+w].min(axis=2) > 248)
        if not 0.2 < len(dx) / (w*h) < .65:
            raise ValueError(f'{path}: white knob not reliably located')
        rows.append(dict(seconds=float(ts), x_px=float(x+dx.mean()+.5), y_px=float(y+dy.mean()+.5),
                         white_area_px=int(len(dx)), file=path.name,
                         sha256=hashlib.sha256(path.read_bytes()).hexdigest()))
    points = np.asarray([(s['x_px'],s['y_px']) for s in rows])
    if points[-1,0] - points[0,0] < w*.20 or np.ptp(points[:,1]) > 1:
        raise ValueError('not a full horizontal step')
    return metadata, t, points, rows


def step(t, omega, damping, delay):
    """Unit step, underdamped second-order system with zero initial velocity."""
    z = damping
    r = np.sqrt(1-z*z)
    u = omega * np.maximum(0, t-delay)
    return 1 - np.exp(-z*u) * (np.cos(r*u)+z/r*np.sin(r*u))


def timing(t, positions):
    # All timings include system/capture latency and are quantized at actual samples.
    progress = positions[:,0]-positions[0,0]
    remaining = np.linalg.norm(positions - positions[-1], axis=1)
    settled = np.maximum.accumulate(remaining[::-1])[::-1]
    end = int(np.argmax(settled <= 1))
    onset = int(np.argmax(progress >= 1))
    return dict(onset_s=float(t[onset]), settled_s=float(t[end]), duration_s=float(t[end]-t[onset]),
                settled_sample_count=len(t)-end, overshoot_px=float(progress.max()-progress[-1]))


def fit(t, positions):
    x = positions[:,0]
    def residual(p):
        return x[0]+(x[-1]-x[0])*step(t,*p) - x
    fit_result = least_squares(residual, [15,.7,.04], bounds=([1,.05,0],[150,.9999,.25]))
    if not fit_result.success:
        raise ValueError(fit_result.message)
    omega, damping, delay = fit_result.x
    return dict(omega_rad_s=omega, damping_ratio=damping, delay_s=delay,
                rms_px=float(np.sqrt(np.mean(fit_result.fun**2))), peak_px=float(np.abs(fit_result.fun).max()),
                fitted_x_px=(fit_result.fun+x).tolist())


def motion_error(t, points, u, candidate):
    # Sample both at common absolute times. Never translate, stretch or warp the traces.
    cadence = float(np.median(np.diff(t[t>=0])))
    if u[0] > 0 or u[-1] < t[-1]:
        raise ValueError('candidate must span the entire post-trigger native take')
    at = np.flatnonzero(t >= 0)
    predicted = np.stack([np.interp(t[at],u,col) for col in candidate.T], axis=-1)
    distances = np.linalg.norm(predicted-points[at], axis=1)
    ref = timing(t,points)
    actual = timing(u,candidate)
    diff = {k:abs(ref[k]-actual[k]) for k in ('onset_s','settled_s','duration_s')}
    passed = (np.max(distances) <= 1 and max(diff.values()) <= cadence and
              ref['settled_sample_count'] >= 2 and actual['settled_sample_count'] >= 2)
    return dict(reference_frame_s=cadence, reference=ref, candidate=actual, error=diff,
                peak_px=float(np.max(distances)), rms_px=float(np.sqrt(np.mean(distances**2))),
                within_tolerance=bool(passed))


def report(directory, other=None):
    metadata, t, points, rows = extract(directory)
    result = dict(metadata=metadata, samples=rows, timing=timing(t, points), fit=fit(t, points))
    if other:
        info, u, candidate, samples = extract(other)
        for key in ['component','state','scale','appearance','width','height','background','active',
                    'accent','controlSize','reduceMotion','reduceTransparency','increaseContrast']:
            if metadata.get(key) != info.get(key):
                raise ValueError(f'condition mismatch: {key}')
        if not metadata.get('osBuild') or metadata['osBuild'] != info.get('targetBuild'):
            raise ValueError('target build mismatch')
        result.update(candidate_metadata=info, candidate_samples=samples,
                      comparison=motion_error(t,points,u,candidate))
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('recording',type=Path)
    parser.add_argument('output',type=Path)
    parser.add_argument('--candidate',type=Path)
    args = parser.parse_args()
    result = report(args.recording, args.candidate)
    args.output.parent.mkdir(parents=True,exist_ok=True)
    args.output.write_text(json.dumps(result,indent=2,allow_nan=False)+'\n')
    print(json.dumps({k:result[k] for k in ('timing','fit','comparison') if k in result}))
    if args.candidate and not result['comparison']['within_tolerance']:
        raise SystemExit(1)
