# Vulkan switch motion on macOS 26.5.2 (25F84)

The Vulkan switch moves earlier than the recorded AppKit switch. At 60 Hz the maximum difference in the measured thumb centers is **5.322 physical pixels**. Both the 1 px geometry gate and the one-reference-frame timing gate fail. The matching static track dimensions do not establish matching motion.

![Native switch observations, Vulkan thumb center and measured residuals](../tests/animation/switch-60.svg)

## Controlled replay

The [native take](../reference/recordings/toggle/frames.json) contains 28 ScreenCaptureKit samples. It captures an active, regular, light-mode NSSwitch with the pink accent, at 1× in a 320 × 160 window. Its track frame is [133, 68, 54, 24] in top-left coordinates. The native trigger is the call setting the animated switch state. The Vulkan trigger is the application changing the bound value to true. This experiment does not measure mouse or keyboard dispatch latency.

The [showcase fixture](../apps/showcase/fixtures.cpp) begins with an off frame before the trigger, applies the new target at zero elapsed time, and advances the widget with each successive simulation interval. The [capture driver](../tools/capture/switch.py) uses a hidden host to render the prefix for each output PNG. Each replay renders the entire prefix through the ordinary widget, spring state, Dear ImGui draw submission, and Vulkan pipeline. It reads back only the final frame of that prefix. File modification time, display refresh and wall-clock performance play no part in this clock. The variable schedule repeats intervals of 1/30, 1/120, 1/75, 1/60 and 1/90 second.

The fixed-cadence archive used separate processes for each prefix. The current capture driver submits the prefixes in one batch to reduce repeated initialization. The fixed-cadence archive used an isolated copy of the x86_64 showcase, SHA-256 `9378dfb5e54bf2dba02922b8f57652097de41b32345b0c136b8d2b32165a1956`, on AMD Radeon RX Renoir Graphics through MoltenVK. The SDL HIDAPI gamepad and libusb paths were disabled for this capture. An earlier attempt stalled while SDL initialized USB joysticks. That attempt supplied no archived frames.

## Measurement

The [trajectory detector](../tools/parameter-fitting/switch_motion.py) finds the centroid of white pixel centers inside the declared track. It uses the same threshold in both sets of PNGs, requiring all three byte channels above 248. This test measures the white thumb center. Track color, highlight, shadow, shape and halo errors require separate visual comparisons. The [static regression](visual-fidelity.md) scores complete stills.

The detector samples the candidate trajectory by linear interpolation at all 27 nonnegative native timestamps. It uses no time alignment beyond the declared triggers. Onset is the first sample at least 1 px right of the start. Settling requires every subsequent sample to remain within 1 px of the final center. The test requires at least two settled samples. Duration runs from onset to settling. Native onset is 71.63 ms, settling 264.24 ms and duration 192.61 ms. The timing tolerance is the median post-trigger reference interval of 16.48 ms.

The first native sample after activation arrives at 71.63 ms. No observation establishes how the thumb moved between activation and that sample. There is another gap from 347.02 ms to 630.72 ms. The earlier [model fit](metrics.md) includes a 45.10 ms delay that may combine scheduling and recording latency. The implementation adds no fitted delay. Repeated captures with denser sampling near activation are needed to separate that latency from the control response.

## Results

Each row links to the raw sample coordinates, timing, comparison and image digests. Errors are absolute magnitudes. Position errors are physical pixels. The timing columns are milliseconds.

| Replay | Images | Peak | RMS | Onset error | Settling error | Duration error | Gate |
|---|---:|---:|---:|---:|---:|---:|---|
| [30 Hz](../tests/animation/switch-30.json) | 27 | 5.322 | 2.538 | 38.30 | 30.91 | 7.39 | Fail |
| [60 Hz](../tests/animation/switch-60.json) | 50 | 5.322 | 2.557 | 38.30 | 30.91 | 7.39 | Fail |
| [120 Hz](../tests/animation/switch-120.json) | 99 | 5.317 | 2.559 | 38.30 | 39.24 | 0.94 | Fail |
| [Variable](../tests/animation/switch-variable.json) | 51 | 5.256 | 2.541 | 38.30 | 43.69 | 5.39 | Fail |

At all 50 activation-relative times shared by two or more cadences, the corresponding GPU PNG bytes were identical. Timestamps were grouped to the nearest nanosecond for this cross-cadence audit only. The largest centroid discrepancy from the independent C++ spring replay across all schedules was 0.0521 px, far smaller than the 5.322 px peak native error. The exact spring integration is consistent across these frame schedules, while its match to native motion remains unresolved.

The first variable-rate capture stopped on frame 17 with Vulkan `VK_ERROR_OUT_OF_POOL_MEMORY`. The next attempt returned `VK_ERROR_INCOMPATIBLE_DRIVER`. No partial trajectory or model-only result from those attempts enters the measured table. The successful variable-rate run used the batch host with a fresh descriptor pool state per job. Its binary SHA-256 was `17d4488a02ecec15d6771f39cb5a4763c091309e4a2bd30c922d7fa130a13780`.

## Reproduction

Run from the project root with the [build and Python dependencies](../README.md) installed.

```sh
SDL_JOYSTICK_HIDAPI=0 SDL_HIDAPI_LIBUSB=0 .venv/bin/python tools/capture/switch.py --keep-all
.venv/bin/python tests/animation/verify.py
.venv/bin/python tests/animation/plot.py
```

The first command writes a report per cadence. Add `--gate` to return a failure status if any comparison misses tolerance. The verification command rechecks the archived PNG hashes, sample metadata, clocks and reported measurements, then compares the rendered positions to the [C++ model replay](../tests/visual/results/replay.json). A successful audit means the results reproduce, including their failures. The trajectory plot uses the archived 60 Hz readbacks and native measurements.

## Final repeat on 2026-12-20

A fresh four-cadence run with the [benchmarked executable](gpu-before-sidebar.json) wrote 227 PNGs, four grouped frame manifests and four trajectory reports to an independent directory. All 235 files matched their archived counterparts byte for byte. The 50 shared instants across cadences also matched. This verifies repeatability of this implementation. All four native trajectory comparisons still fail.
