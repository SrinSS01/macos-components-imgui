# Reference comparison

Use the original opaque PNGs and their JSON sidecars. Run commands from the repository root after capturing native images and rendering matching Vulkan cases. These examples use a Python 3.13 environment. Substitute the interpreter path on Windows.

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r tools/visual-diff/requirements.txt
.venv/bin/python -m unittest discover -s tests/visual -v
.venv/bin/python tools/visual-diff/compare.py reference/screenshots/button.png build/button.png build/report/button --gate
.venv/bin/python tools/visual-diff/suite.py reference/screenshots build build/report --only button toggle menu popover glass --gate
```

For an environment created with uv, install dependencies with `uv pip install --python .venv/bin/python -r tools/visual-diff/requirements.txt`. The tested versions are in [versions-tested.txt](../tools/visual-diff/versions-tested.txt).

Omit `--only` to cover all native PNGs recursively. The candidate must use the same path relative to its root. Each comparison writes `metrics.json`, a lossless per-channel `absolute.png`, a false-color `heatmap.png` and an equal-weight sRGB `overlay.png`. The suite reports missing or malformed cases in `summary.json`. The optional gate returns nonzero for failures, missing evidence or missing cases. Inspect the summary for the current run before consulting individual case directories left over from an earlier run.

## Static protocol

- Both cameras use the entire raster with top-left origin. The comparator rejects different dimensions, transparency, non-RGB and non-8-bit captures. It never crops, rescales, registers, warps or masks. SHA-256 hashes in the report identify the PNGs. If both uncompressed sRGB rasters match, this does not imply the source file bytes or the color-managed display outputs match.
- Pillow and LittleCMS convert ICC-tagged inputs to 8-bit sRGB using relative colorimetric intent. An explicit sRGB chunk or `colorSpace` metadata can declare sRGB for unprofiled input. Otherwise the tool marks validation pending. Ambiguous gamma/chromaticity-only files are rejected.
- Require the same component, state, appearance, scale, dimensions, controlled background, control size, active flag and reference `osBuild` versus candidate `targetBuild`. Check accent, accessibility, label, value and size when recorded. The earliest five native fixtures lacked accent, locale and accessibility flags. [Their replacements](evidence.md) retain all three settings. `unrecorded_conditions` identifies missing fields. Locale conflicts block comparison if both sides declare a locale. A numerical pass is confined to recorded conditions and observed pixels. It cannot certify unrecorded settings or variations.
- `frame` is [x, y, width, height] in logical points. `baseline` is a top-origin position in points. The maximum discrepancy across all four edges and both dimensions, and the baseline deviation for text, each must be ≤1 physical pixel. These fields check declared layout. A matching declared baseline can conceal different font metrics, raster origins or hinting. Independently, the bidirectional maximum nearest-edge distance must be ≤1 px. Edges are the union of RGB Canny detections using sigma 1, reflected padding and thresholds 0.05 and 0.1 on [0,1]. A missing edge set on one side fails. This detector is sensitive to glyph differences and may miss low-contrast boundaries.
- Count all changed pixels and calculate absolute channel sum, mean and maximum in byte units. SSIM uses the mean of all pixels of the RGB similarity map, including reflected borders, Gaussian sigma 1.5, population covariance and range 1. Require SSIM ≥0.99. Convert sRGB to Lab D65 and require median CIEDE2000 ≤1. The mean, p95 and maximum expose discrepancies that can disappear in the median on a large uniform background. A static tolerance pass can include thousands of changed pixels. Only zero changed normalized pixels indicates identical normalized rasters.
- For heatmap intensity d equal to the largest absolute byte error per pixel, display the clamped RGB triple (4d, 4d−128, 2d−192). The numerical metrics use original normalized samples.

## Fitted shapes and switch motion

```sh
mkdir -p build tests/visual/results
.venv/bin/python tools/parameter-fitting/fit_geometry.py > tests/visual/results/geometry.json
.venv/bin/python tools/parameter-fitting/switch_motion.py reference/recordings/toggle tests/visual/results/motion.json
c++ -std=c++20 -Iinclude tests/visual/replay.cpp -o build/replay
build/replay > tests/visual/results/replay.csv
.venv/bin/python tests/visual/replay.py tests/visual/results/replay.csv
```

[Geometry results](../tests/visual/results/geometry.json) apply to 25F84 light regular controls at 1×. Least squares over the 9×9 upper-left corner using 128 horizontal samples per pixel gave the same effective superellipse radius 8.892 and exponent 3.228 for the push button and popup. Normalized coverage RMS was 0.0300 versus 0.0370 for the best circular arc. The estimator infers fractional coverage from the observed 238 and 220 byte levels. The on-switch shadow fit used a Gaussian over the exterior of the full track box. Its inferred center was (168.94,82.85), with 13.62 peak byte attenuation and sigmas (13.78,11.98). These are approximating functions derived from one background. The fitting regions serve parameter estimation only. Every pixel remains in the regression scores.

[Native trajectory](../tests/visual/results/motion.json) uses 28 timestamped frames, measuring the centroid of pixel centers with all channels above 248 inside the declared light-mode track. It follows the white thumb moving from x=151 to 169. Onset is the first sampled displacement ≥1 px. Settling is the first sampled position after which all remaining samples stay within 1 px of the final observation. Duration is the difference between those times. The recording is sparse. One pre-trigger sample precedes the first post-trigger observation at 71.63 ms and there is a gap between 347.02 and 630.72 ms. The sampled 264.24 ms settling time and 0.5 px overshoot cannot resolve unseen motion.

A second-order unit step with zero initial velocity fit the captured data at 13.5789 rad/s, damping ratio 0.72447 and delay 45.10 ms. The fitted RMS was 0.356 px and peak error was 1.208 px on the same data. The delay could combine AppKit scheduling, display latency and capture timing. These observations do not establish a private native implementation.

[Replay measurements](../tests/visual/results/replay.json) exercise the C++ Spring model with the toggle parameters and zero added latency. The model uses the fixture endpoints and a stationary y coordinate. This is a model comparison, separate from an end-to-end Vulkan recording. All four cadences miss the trajectory and timing thresholds. At 60 Hz, peak displacement error was 5.31 px, RMS 2.55 px. The model settled 30.91 ms early. No time translation is applied. The median native post-trigger frame interval was 16.48 ms.

The [end-to-end GPU report](motion.md) compares actual Vulkan readbacks to the same native recording.

![Native observations and deterministic Spring replay](../tests/visual/results/replay.svg)

For two actual light off-to-on recordings, pass `--candidate <directory>` to switch_motion.py. Use matching frame metadata with `targetBuild` for the candidate, monotonic `timestamps` and `triggerTime` in seconds, a pre-trigger sample, and sequential 0000.png etc. Candidate timestamps must cover the native post-trigger observations. Candidate positions are linearly interpolated only to the native timestamp grid. Peak Euclidean displacement must be ≤1 px, onset, duration and settling errors ≤1 median observed reference interval, and at least two samples must support settling. Motion analysis here is limited to this switch sequence.
