# Visual fidelity on macOS 26.5.2 (25F84)

On 2026-12-21, the Vulkan host rendered 244 stills against 244 native references. **135 cases met the static tolerances, 105 were outside tolerance, and 4 lacked baseline evidence. No normalized image was pixel-identical.** The results apply to the tested combinations of state, size, appearance and background.

The [complete machine-readable report](../tests/visual/current/report/summary.json) tracks all 38 sample names and their available combinations. Each case has a native PNG, a [Vulkan PNG](../tests/visual/current/vulkan), and a [metrics folder](../tests/visual/current/report) with absolute RGB differences, a false-color heatmap, equal-weight overlay, hashes and metadata. Both PNG digests and sidecars were checked against the 244 saved reports. The native population contains repeated conditions, such as primary and optical checkerboards. The pass fraction is not an independent estimate of generalization.

## Same-device comparison on 2026-12-22

The NVIDIA GTX 1650 run under MoltenVK 1.4.2 on macOS 26.5.2 produced 134 passes. The only gate outcome that differed from the AMD archive was the purple prominent button. Maximum edge deviation was 1.414 px on NVIDIA and 1 px on AMD. Rerendering the complete set with the previous revision (61ed4ae) on NVIDIA produced identical RGB values to this update across all 244 frames. The AMD report remains the comparison browser’s dataset. These fixtures use Core Text and exclude the new paired arrows. See [N20–N22](evidence.md) for the separate screenshot measurements, portable font probe and layout checks.

## System font comparison

The [light](typography.png) and [dark](typography-dark.png) Type & Color pages use the system adapter. The table compares the previous FreeType build (5cb690b) with this revision on the same 1× host. Errors include the entire frame. The new run also includes the control contrast and pop-up mark corrections described in [N19](evidence.md). The archive supplied calibration data, so the results measure agreement on known examples.

| Fixture | Previous MAE | Current MAE | Current SSIM | Maximum edge error (px) |
|---|---:|---:|---:|---:|
| [label](../tests/visual/current/report/label/metrics.json) | 0.09342 | 0.00363 | 0.9999993 | 0.000 |
| [dark/label](../tests/visual/current/report/dark/label/metrics.json) | 0.14779 | 0.00570 | 0.9999986 | 1.000 |
| [button](../tests/visual/current/report/button/metrics.json) | 0.14650 | 0.00414 | 0.9999848 | 2.000 |
| [dark/button](../tests/visual/current/report/dark/button/metrics.json) | 0.23068 | 0.00279 | 0.9999851 | 1.000 |
| [text](../tests/visual/current/report/text/metrics.json) | 0.10926 | 0.00701 | 0.9998673 | 1.000 |
| [disabled/menu](../tests/visual/current/report/disabled/menu/metrics.json) | 0.72002 | 0.00727 | 0.9999366 | 1.000 |
| [date](../tests/visual/current/report/date/metrics.json) | 0.83957 | 0.87881 | 0.9841344 | 3.606 |
| [time](../tests/visual/current/report/time/metrics.json) | 1.09990 | 1.30943 | 0.9742445 | 3.606 |

Across all 244 pairs, MAE decreased for 106, increased for 25 and stayed unchanged for 113. All 75 earlier passes remain within tolerance. The 25 increased errors include the date and time controls and some mini, small, large and extra-large controls. Their layout and type size still need calibration. The light button's maximum channel error is three levels, but the maximum Canny edge deviation is two pixels. The report applies the original one-pixel gate. There is no independent native Retina comparison yet.

## Representative measurements

These cases use the regular size, normal state, light appearance and 1× backing unless marked otherwise. Edge is the maximum bidirectional Canny distance in physical pixels. MAE is per channel in 8-bit units. Each row links to the complete case.

| Case | SSIM | Median ΔE00 | MAE | Edge | Changed pixels out of 51,200 | Result |
|---|---:|---:|---:|---:|---:|---|
| [button](../tests/visual/current/report/button/metrics.json) | 0.999985 | 0.000 | 0.004 | 2.000 | 187 | outside tolerance |
| [toggle](../tests/visual/current/report/toggle/metrics.json) | 0.998490 | 0.000 | 0.109 | 1.000 | 2,131 | within static tolerance |
| [menu](../tests/visual/current/report/menu/metrics.json) | 0.999918 | 0.000 | 0.017 | 1.000 | 227 | within static tolerance |
| [popover](../tests/visual/current/report/popover/metrics.json) | 0.996627 | 0.000 | 0.131 | 1.000 | 1,054 | within static tolerance |
| [glass](../tests/visual/current/report/glass/metrics.json) | 0.997530 | 0.296 | 0.659 | 3.000 | 35,281 | outside tolerance |
| [dark/glass](../tests/visual/current/report/dark/glass/metrics.json) | 0.996819 | 0.212 | 0.626 | 2.236 | 30,538 | outside tolerance |
| [optics/black/glass](../tests/visual/current/report/optics/black/glass/metrics.json) | 0.997874 | 0.000 | 0.193 | 1.000 | 748 | within static tolerance |
| [optics/stripes/glass](../tests/visual/current/report/optics/stripes/glass/metrics.json) | 0.999035 | 0.000 | 0.829 | 1.414 | 19,636 | outside tolerance |
| [optics/text/glass](../tests/visual/current/report/optics/text/glass/metrics.json) | 0.964153 | 0.214 | 4.987 | 28.018 | 35,032 | outside tolerance |
| [inactive/optics/checker/glass](../tests/visual/current/report/inactive/optics/checker/glass/metrics.json) | 0.993301 | 0.000 | 0.375 | 3.000 | 11,897 | outside tolerance |
| [inactive/optics/photo/glass](../tests/visual/current/report/inactive/optics/photo/glass/metrics.json) | 0.991553 | 0.000 | 0.758 | 15.133 | 13,594 | outside tolerance |
| [inactive/optics/overlap/glass](../tests/visual/current/report/inactive/optics/overlap/glass/metrics.json) | 0.989469 | 0.000 | 1.260 | 5.099 | 16,370 | outside tolerance |
| [inactive/optics/photoOverlap/glass](../tests/visual/current/report/inactive/optics/photoOverlap/glass/metrics.json) | 0.983037 | 0.000 | 2.879 | 9.220 | 17,333 | outside tolerance |
| [checkbox](../tests/visual/current/report/checkbox/metrics.json) | 0.999887 | 0.000 | 0.019 | 1.000 | 285 | within static tolerance |
| [slider](../tests/visual/current/report/slider/metrics.json) | 0.999194 | 0.000 | 0.130 | 1.414 | 3,066 | outside tolerance |
| [stepper](../tests/visual/current/report/stepper/metrics.json) | 0.999581 | 0.000 | 0.046 | 1.000 | 146 | within static tolerance |
| [color](../tests/visual/current/report/color/metrics.json) | 0.999745 | 0.000 | 0.024 | 1.000 | 256 | within static tolerance |
| [text](../tests/visual/current/report/text/metrics.json) | 0.999867 | 0.000 | 0.007 | 1.000 | 181 | within static tolerance |
| [combo](../tests/visual/current/report/combo/metrics.json) | 0.998125 | 0.000 | 0.056 | 1.414 | 258 | outside tolerance |
| [date](../tests/visual/current/report/date/metrics.json) | 0.984134 | 0.000 | 0.879 | 3.606 | 679 | outside tolerance |
| [time](../tests/visual/current/report/time/metrics.json) | 0.974245 | 0.000 | 1.309 | 3.606 | 869 | outside tolerance |
| [spinner](../tests/visual/current/report/spinner/metrics.json) | 0.993401 | 0.000 | 0.355 | 1.414 | 359 | outside tolerance |

| Native | Vulkan | Difference | Overlay |
|---|---|---|---|
| ![AppKit button](../reference/screenshots/button.png) | ![MacUI button](../tests/visual/current/vulkan/button.png) | ![Button heatmap](../tests/visual/current/report/button/heatmap.png) | ![Button overlay](../tests/visual/current/report/button/overlay.png) |
| ![AppKit switch](../reference/screenshots/toggle.png) | ![MacUI switch](../tests/visual/current/vulkan/toggle.png) | ![Switch heatmap](../tests/visual/current/report/toggle/heatmap.png) | ![Switch overlay](../tests/visual/current/report/toggle/overlay.png) |
| ![AppKit glass](../reference/screenshots/glass.png) | ![MacUI glass](../tests/visual/current/vulkan/glass.png) | ![Glass heatmap](../tests/visual/current/report/glass/heatmap.png) | ![Glass overlay](../tests/visual/current/report/glass/overlay.png) |

## Conditions and remaining discrepancies

- The [native archive](native.md) contains AppKit and SwiftUI captures. The reconstruction ran at 320 × 160 using the local regular and bold system faces with Core Text, SDL3, MoltenVK 1.4.2 and AMD Radeon RX Renoir Graphics. Every reconstruction came from a Vulkan readback. No cropping, masking, registration or rescaling was used. The [metric definitions](metrics.md) and [evidence ledger](evidence.md) describe the calibration and limitations.
- The standard light button and checkerboard glass meet the SSIM and median ΔE00 gates but miss the maximum edge gate. A uniform surround can hide local errors in the median. Compare absolute differences and count changed pixels. The switch has 2,131 changed pixels despite passing all static thresholds.
- Across the full archive 105 cases missed the maximum edge gate, 34 missed SSIM, 12 missed the baseline limit, 0 missed the frame limit and 0 missed median ΔE00. These counts overlap. Group box and multiline editor in both appearances lack reported native baselines.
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

## Video player calibration

The [separate WebKit report](player.md) compares three full 856 × 480 frames. The reference uses decoded H.264 and the candidate uses a measured flat input color. These pairs are excluded from the 244-case AppKit and SwiftUI summary. The player is pending validation.

Desktop Cinema has a separate [TV calibration report](player.md#tv-measurements) and [fixed-region replay](../tests/visual/tv_volume.py). The supplied volume crop, [desktop window](../tests/visual/tv_window.py) and [open track menus](../tests/visual/tv_menus.py) have separate measurements. The largely black window scores 0.99792 SSIM including the additional full-screen button. Its maximum edge deviation is 42 px. The subtitles and audio panels score 0.95568 and 0.97142 respectively. The overlays remain below the acceptance criteria.

## Sidebar material calibration

The [18 sidebar replays](sidebar.md#material-and-motion) compare the full width below the native list in two active appearances. These are separate from the static AppKit reference catalogue. All 12 neutral or nonoverlapping cases meet the SSIM, median ΔE and maximum edge thresholds in that region. All six overlaps remain outside at least one tolerance. See [before](../tests/visual/sidebar/before/metrics.json) and [current](../tests/visual/sidebar/current/metrics.json).

## Detail scroll edge · 2026-12-27

[Separate 18-case calibration](scroll-edge.md#scope-and-discrepancies) on the 25F84 AppKit split view covers nine offsets per appearance at 1×. SSIM ≥ 0.9920, median ΔE2000 ≤ 1.192. The light resting chart matches. [Preserving the document color](scroll-edge.md#uniform-canvas) eliminates the toolbar band in both appearances and leaves the dark resting chart slightly darker than AppKit. All 16 scrolled charts miss the one-pixel maximum edge gate. The [measured pattern](../tests/visual/scroll-edge/metrics.json) excludes unrelated window chrome. These results are separate from the 244 stills above.
