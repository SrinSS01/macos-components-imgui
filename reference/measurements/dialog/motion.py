"""Extract 1x full-width transitions from Dialog.swift --motion --light --confirm --cancel."""
import json
from pathlib import Path
import sys

import numpy as np


def measure(frame):
    # G channel, full middle band. The first and last crossings mark the rim.
    green = frame[:, :, 1].astype(float)
    host, paper = green[40, 50], green[180, 240]
    row = green[147:182].mean(axis=0)
    xs = np.where(row[64:416] > (host + paper) / 2)[0]
    width = int(xs[-1] - xs[0] + 1) if paper > host + 2 and len(xs) else None
    # Invert light material transfer on the neutral backdrop (see fit.py).
    full = 220 + .24 * (host - 125)
    return [width, int(host), int(paper), round((host-32)/93, 4),
            round((paper-host)/(full-host), 4)]


def extract(prefix, opening):
    meta = json.loads(Path(prefix+'.json').read_text())
    assert meta['scale'] == 1 and '--light' in meta['arguments']
    frames = np.memmap(prefix+'.bgra', dtype='uint8', mode='r').reshape(-1, 360, 480, 4)
    assert len(frames) == len(meta['seconds'])
    times = np.array(meta.pop('seconds'))
    active = [measure(frame) for frame in frames]
    if opening:
        start = next(i for i, v in enumerate(active) if v[0]) - 1
        end = next(i for i, v in enumerate(active) if v[1] == 125)
        origin = times[start]
    else:
        origin = meta['close']
        start = np.searchsorted(times, origin) - 1
        end = next(i for i in range(start+1, len(active)) if active[i][1:3] == [32, 32])
    assert start >= 0
    meta['originSeconds'] = float(origin)
    meta['frames'] = [[round((times[i]-origin)*1000, 3), *active[i]] for i in range(start, end+1)]
    return meta


if __name__ == '__main__':
    print(json.dumps(dict(columns=['ms', 'widthPx', 'hostG', 'paperG', 'veil', 'opacity'],
                          opening=extract(sys.argv[1], True), dismissal=extract(sys.argv[2], False)),
                     indent=2))
