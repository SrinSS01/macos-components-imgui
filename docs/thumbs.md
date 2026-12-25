# Slider and switch tracking

On the Liquid Glass page press **Refraction**, **Accent tint** or **Play backdrop**. Hold to inspect the glass. Drag to change the slider continuously or preview the other switch position. A short click interrupts the transition. Dragging a switch across the midpoint and back cancels the change.

[Slider in the showcase](held-slider.png) · [Off switch](held-toggle.png) · [On switch](held-on.png)

See the [slider optics report](slider-optics.md) for matched pink and blue captures, local color errors and the [80-frame before/after viewer](slider-optics.html).

## Evidence and implementation

The [AppKit probe](../reference/measurements/held/README.md) recorded 595 frames across 11 trials on 26.5.2 build 25F84. NSSliderCell received direct tracking calls. NSSwitch received process-local pointer events. Each trial used regular size at 1× with the pink system accent. Timings include capture latency. See [observations](../reference/measurements/held/analysis.json) for sample times and switch reversals.

- The slider thumb grows from 20 × 16 to 25 × 20 pt. The track remains visible through it. The 160 pt slider changed by 16/135 and 32/135 during the two drag steps. The [slider](../src/components/selection.cpp) keeps the initial grab offset and uses the raised thumb width to compute pointer travel.
- The [switch](../src/components/controls.cpp) grows from a 32 × 20 pt thumb to a 50 × 30 pt lens with an additional lower highlight. The switch previews on at or to the right of the midpoint, then commits the bound value on release. With no preview change, a click toggles. The return value indicates a committed change. The projected rail height is 18 pt in a regular switch.
- The [shared drawing code](../src/components/thumb.hpp) issues a Vulkan callback after the rail. The [fragment shader](../shaders/glass/material.frag) samples that attachment directly at level zero. Its independently constructed capsule model combines an inset switch projection with convex bevel refraction and RGB dispersion, multi-tap inner dome cushion shading, Beer-Lambert and Fresnel perimeter reflection with a crossing-track meniscus, and a three-part multiplicative elevated drop shadow (perimeter contact occlusion, near umbra and downward-displaced penumbra). At rest there is no thumb pass. Without a callback or with Reduce Transparency the enlarged thumb stays opaque. Reduce Motion snaps to each endpoint. The showcase supplies the callback automatically.
- The [fit](../tools/parameter-fitting/thumb.py) models the dark switch left edge and dark slider center green channel with a bounded spring. It also fits a logistic falloff outside each raised thumb in both appearances. The [parameters](../tests/visual/results/thumb-fit.json) are estimates. The input path omits fitted presentation delays and stops expansion at its endpoint. Release reuses the fit. Other sizes, accents, densities, rim lighting and interruption dynamics remain provisional.

## Results

The [full-frame report](../tests/visual/thumb/summary.json) compares the held state and two drag positions in each appearance, including all shadow pixels. The reference is the last complete frame before the next gesture event. The Vulkan capture is a settled frame in the same phase. This measures static appearance during tracking. It does not score frame-by-frame timing.

| State | Native | Vulkan | Heatmap |
|---|---|---|---|
| Slider held | [AppKit](../reference/measurements/held/slider-dark/0027.png) | [Vulkan](../tests/visual/thumb/slider-dark-held.png) | [Difference](../tests/visual/thumb/slider-dark-held/heatmap.png) |
| Switch held | [AppKit](../reference/measurements/held/toggle-dark/0014.png) | [Vulkan](../tests/visual/thumb/toggle-dark-held.png) | [Difference](../tests/visual/thumb/toggle-dark-held/heatmap.png) |
| Switch dragged | [AppKit](../reference/measurements/held/toggle-dark/0042.png) | [Vulkan](../tests/visual/thumb/toggle-dark-drag.png) | [Difference](../tests/visual/thumb/toggle-dark-drag/heatmap.png) |

These archived numbers precede the [shared lighting update and new switch comparisons](glass-controls/README.md). The six slider comparisons clear 0.99 SSIM (0.998727 to 0.998988), and the six switch comparisons range from 0.986799 to 0.991741 after replacing the borderless dark additive pink glow with the multiplicative elevated drop shadow and accent-independent Fresnel rim reflection ([N27](evidence.md)). Maximum Canny edge distance improves to 1.41–5.39 px across the switch states (1.41 px on dark dragged switch, 5.39 px at the light held switch shadow). Remaining differences include the borderless 25F84 dark probe's positive ambient glow versus grouped-card drop shadows, 1× AA rounding and track edges. The tests use the calibration samples, so these results do not establish generalization. Both components remain validation pending.

## Reproduction

Run after building the showcase and installing the project Python dependencies. The GPU CTest needs MACUI_GPU_TESTS enabled. The visual script records failures in the summary. It exits with an error if capture conditions differ.

```sh
ctest --test-dir build --output-on-failure
./build/showcase --appearance dark --hold Refraction --frames 60 --output build/held-slider.png
./build/showcase --appearance dark --hold tint --frames 60 --output build/held-switch.png
./build/showcase --sample tracking/dark/toggle --frames 95 --output build/dragged.png
.venv/bin/python tools/parameter-fitting/thumb.py
.venv/bin/python tests/visual/thumb.py --output build/thumb-report
```

The dashboard resolves the enabled slider or switch by its semantic name on frame one. The hidden host then queues ordinary ImGui pointer events. The isolated 60 Hz fixtures press on frame 7, drag on frames 43 and 70, and release on frame 100. The click fixture releases on frame 12, the closest frame following the native 75 ms release.
