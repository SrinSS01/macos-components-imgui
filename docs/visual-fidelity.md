# Visual fidelity on macOS 26.5.2 (25F84)

On 2026-12-20, the Vulkan host rendered 244 stills against 244 native references. **75 cases met the static tolerances, 165 were outside tolerance, and 4 lacked baseline evidence. No normalized image was pixel-identical.** The results apply to the tested combinations of state, size, appearance and background.

The [complete machine-readable report](../tests/visual/current/report/summary.json) tracks all 38 sample names and their available combinations. Each case has a native PNG, a [Vulkan PNG](../tests/visual/current/vulkan), and a [metrics folder](../tests/visual/current/report) with absolute RGB differences, a false-color heatmap, equal-weight overlay, hashes and metadata. Both PNG digests and sidecars were checked against the 244 saved reports. The native population contains repeated conditions, such as primary and optical checkerboards. The pass fraction is not an independent estimate of generalization.

## Representative measurements

These cases use the regular size, normal state, light appearance and 1× backing unless marked otherwise. Edge is the maximum bidirectional Canny distance in physical pixels. MAE is per channel in 8-bit units. Each row links to the complete case.

| Case | SSIM | Median ΔE00 | MAE | Edge | Changed pixels out of 51,200 | Result |
|---|---:|---:|---:|---:|---:|---|
| [button](../tests/visual/current/report/button/metrics.json) | 0.999070 | 0.000 | 0.147 | 2.000 | 371 | outside tolerance |
| [toggle](../tests/visual/current/report/toggle/metrics.json) | 0.998490 | 0.000 | 0.109 | 1.000 | 2,131 | within static tolerance |
| [menu](../tests/visual/current/report/menu/metrics.json) | 0.998217 | 0.000 | 0.186 | 2.000 | 392 | outside tolerance |
| [popover](../tests/visual/current/report/popover/metrics.json) | 0.996241 | 0.000 | 0.165 | 1.414 | 1,103 | outside tolerance |
| [glass](../tests/visual/current/report/glass/metrics.json) | 0.997530 | 0.296 | 0.659 | 3.000 | 35,281 | outside tolerance |
| [dark/glass](../tests/visual/current/report/dark/glass/metrics.json) | 0.996819 | 0.212 | 0.626 | 2.236 | 30,538 | outside tolerance |
| [optics/black/glass](../tests/visual/current/report/optics/black/glass/metrics.json) | 0.997874 | 0.000 | 0.193 | 1.000 | 748 | within static tolerance |
| [optics/stripes/glass](../tests/visual/current/report/optics/stripes/glass/metrics.json) | 0.999035 | 0.000 | 0.829 | 1.414 | 19,636 | outside tolerance |
| [optics/text/glass](../tests/visual/current/report/optics/text/glass/metrics.json) | 0.890226 | 0.216 | 11.581 | 32.558 | 37,100 | outside tolerance |
| [inactive/optics/checker/glass](../tests/visual/current/report/inactive/optics/checker/glass/metrics.json) | 0.993301 | 0.000 | 0.375 | 3.000 | 11,897 | outside tolerance |
| [inactive/optics/photo/glass](../tests/visual/current/report/inactive/optics/photo/glass/metrics.json) | 0.991553 | 0.000 | 0.758 | 15.133 | 13,594 | outside tolerance |
| [inactive/optics/overlap/glass](../tests/visual/current/report/inactive/optics/overlap/glass/metrics.json) | 0.989469 | 0.000 | 1.260 | 5.099 | 16,370 | outside tolerance |
| [inactive/optics/photoOverlap/glass](../tests/visual/current/report/inactive/optics/photoOverlap/glass/metrics.json) | 0.983037 | 0.000 | 2.879 | 9.220 | 17,333 | outside tolerance |
| [checkbox](../tests/visual/current/report/checkbox/metrics.json) | 0.999172 | 0.000 | 0.142 | 2.000 | 371 | outside tolerance |
| [slider](../tests/visual/current/report/slider/metrics.json) | 0.999194 | 0.000 | 0.130 | 1.414 | 3,066 | outside tolerance |
| [stepper](../tests/visual/current/report/stepper/metrics.json) | 0.999581 | 0.000 | 0.046 | 1.000 | 146 | within static tolerance |
| [color](../tests/visual/current/report/color/metrics.json) | 0.999745 | 0.000 | 0.024 | 1.000 | 256 | within static tolerance |
| [text](../tests/visual/current/report/text/metrics.json) | 0.999291 | 0.000 | 0.109 | 2.000 | 290 | outside tolerance |
| [combo](../tests/visual/current/report/combo/metrics.json) | 0.997657 | 0.000 | 0.134 | 2.000 | 336 | outside tolerance |
| [date](../tests/visual/current/report/date/metrics.json) | 0.983985 | 0.000 | 0.840 | 3.606 | 696 | outside tolerance |
| [time](../tests/visual/current/report/time/metrics.json) | 0.978653 | 0.000 | 1.100 | 3.606 | 841 | outside tolerance |
| [spinner](../tests/visual/current/report/spinner/metrics.json) | 0.993401 | 0.000 | 0.355 | 1.414 | 359 | outside tolerance |

| Native | Vulkan | Difference | Overlay |
|---|---|---|---|
| ![AppKit button](../reference/screenshots/button.png) | ![MacUI button](../tests/visual/current/vulkan/button.png) | ![Button heatmap](../tests/visual/current/report/button/heatmap.png) | ![Button overlay](../tests/visual/current/report/button/overlay.png) |
| ![AppKit switch](../reference/screenshots/toggle.png) | ![MacUI switch](../tests/visual/current/vulkan/toggle.png) | ![Switch heatmap](../tests/visual/current/report/toggle/heatmap.png) | ![Switch overlay](../tests/visual/current/report/toggle/overlay.png) |
| ![AppKit glass](../reference/screenshots/glass.png) | ![MacUI glass](../tests/visual/current/vulkan/glass.png) | ![Glass heatmap](../tests/visual/current/report/glass/heatmap.png) | ![Glass overlay](../tests/visual/current/report/glass/overlay.png) |

## Conditions and remaining discrepancies

- The [native archive](native.md) contains AppKit and SwiftUI captures. The reconstruction ran at 320 × 160 using the local SFNS font with FreeType, SDL3, MoltenVK 1.4.2 and AMD Radeon RX Renoir Graphics. Every reconstruction came from a Vulkan readback. No cropping, masking, registration or rescaling was used. The [metric definitions](metrics.md) and [evidence ledger](evidence.md) describe the calibration and limitations.
- The primary button, closed popup, popover and checkerboard glass all meet the SSIM and median ΔE00 gates but miss the maximum edge gate. A uniform surround can hide local errors in the median. Compare absolute differences and count changed pixels. The switch has 2,131 changed pixels despite passing all static thresholds.
- Across the full archive 168 cases missed the maximum edge gate, 42 missed SSIM, 12 missed the baseline limit, 0 missed the frame limit and 0 missed median ΔE00. These counts overlap. Group box and multiline editor in both appearances lack reported native baselines.
- The library now keeps the switch layout and interaction frame at 54 × 24 for all five measured control sizes and draws the measured track separately. All four nonregular on-state samples pass. The edge metric independently tests the visual output.
- Text placement, glyph advances and antialiasing remain visibly different. The combo reports a 4 px baseline difference and the date and time pickers 5 px. Native firstBaselineOffsetFromTop is a layout metric and may differ from visible ink. The text backdrop is redrawn with the independently loaded font, so its high error includes background typography as well as optics. Full-frame text comparisons remain in the score.
- The fixture sets the active appearance flag independently of SDL window activation. Controls without a distinct inactive branch reuse active visuals, which leaves visible differences. The controls model selected and pressed states through ImGui activation and synthetic pointer events. A requested press, hover, field focus or text selection must be established before capture. These probes do not validate native gesture timing. The app uses fixed English strings, with no locale-specific shaping verified. Locale remains unrecorded on the Vulkan side.
- Glass calibration reuses the optical probes in this report. Additional inactive tests include a photograph, two overlapping plates and their combination. All six photo or overlap samples still miss at least one gate. See [glass experiments](glass.md) for evidence and limitations.
- Static spinner phase is unsynchronized. [End-to-end switch replay](motion.md) misses trajectory and timing gates at all four tested cadences.

## Reproduce

From the project root with the built showcase and Python dependencies described in [metrics.md](metrics.md), run the following.

```sh
ctest --test-dir build --output-on-failure
.venv/bin/python tools/capture/regress.py --build build --output tests/visual/current
.venv/bin/python tools/visual-diff/suite.py reference/screenshots tests/visual/current/vulkan tests/visual/current/report --gate
```

The first Python command submits one batch to a hidden Vulkan host. The final command scores the archived PNGs again and returns a failure for unresolved discrepancies. Capture needs a graphics session. Changing the GPU, font or reference conditions requires a separate report.
