"""Summarize complete sRGB samples. No retiming or resampling."""
import json
from pathlib import Path
import sys

import numpy as np
from PIL import Image


def rim(green, x, slider):
    """Scan each axis toward the thumb center until a local step of eight levels."""
    def bounds(line, center, span):
        return [next(i for i in range(center + span * sign, center, -sign)
                     if abs(line[i] - line[i+sign]) >= 8) for sign in (-1, 1)]

    left, right = bounds(green[80], x, 19 if slider else 31)
    top, bottom = bounds(green[:, x], 80, 24)
    return [left, top, right-left+1, bottom-top+1]


def measure(path):
    meta = json.loads((path / "frames.json").read_text())
    events = meta["events"]
    pts = meta["timestamps"]
    assert meta["scale"] == 1 and meta["key"] and all(e["key"] for e in events)
    assert len(pts) == len(list(path.glob("*.png")))
    assert all(t < u for t, u in zip(pts, pts[1:]))
    slider = meta["class"] == "NSSlider"
    x = events[0]["x"]
    tap = len(events) == 2
    released_x = x if slider and tap else 193 if slider else (169 if meta["endValue"] else 151)
    start = events[0]["time"]
    end = events[-1]["time"]
    images = []
    for i in range(len(pts)):
        with Image.open(path / f"{i:04}.png") as image:
            assert image.size == (320, 160)
            images.append(np.array(image, dtype=int)[:, :, :3])
    pixels = np.array(images)
    down = pixels[:, 80, x, 1]
    up = pixels[:, 80, released_x, 1]
    frames = [max(i for i, t in enumerate(pts) if t < e["time"]) for e in events]
    record = {
        "eventX": [e["x"] for e in events],
        "valueBeforeEvent": [e["value"] for e in events],
        "eventMs": [round((e["time"] - start)*1000, 2) for e in events],
        "lastFrameBeforeEvent": frames,
        "endValue": meta["endValue"],
        "releaseProbeX": released_x,
        "ms_initialXGreen_finalXGreen": [[round((t-start)*1000, 2), int(d), int(u)]
                                        for t, d, u in zip(pts, down, up)],
    }
    if tap:
        record["minGreenAtInitialXBefore150ms"] = int(min(
            d for d, t in zip(down, pts) if 0 <= t-start < 0.15))
    elif path.name in {"slider-light", "slider-dark", "toggle-light", "toggle-dark"}:
        held = frames[1]
        record["heldRimXYWH"] = rim(pixels[held, :, :, 1], x, slider)
        record["rgbAtIdleHeldDragReleased"] = {
            str(column): pixels[[0, held, frames[-1], -1], 80, column].tolist()
            for column in ([100, 154, 160, 220] if slider else [136, 151, 169, 183])
        }
        def settled(g, a, b, t0):
            first = 1 + max((i for i in range(a, b) if g[i] != g[b]), default=a-1)
            return round(1000*(pts[first]-t0), 2)
        record["downGreenSettledMs"] = settled(down, frames[0], held, start)
        record["upGreenSettledMs"] = settled(up, frames[-1], len(pts)-1, end)
    return record


if __name__ == "__main__":
    paths = (map(Path, sys.argv[1:]) if len(sys.argv)>1 else
             (p.parent for p in sorted(Path(__file__).parent.glob("*/frames.json"))))
    print(json.dumps({p.name: measure(p) for p in paths}, indent=2))
