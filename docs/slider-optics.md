# Slider optics

[Open the offline comparison](slider-optics.html) to inspect the 80 matched frames. The selector includes resting, pressed, dragged and released controls with pink and blue accents in both appearances. Toggle between the full frame and 5× inspection. The report embeds the original PNG bytes and the comparator's heatmaps. Only the viewer magnifies pixels.

| Regular slider, held at 50% | Native | Before | After |
|---|---|---|---|
| Dark, pink | ![Native pink](../reference/measurements/slider-lens/dark/held.png) | ![Prior pink](slider-before-dark.png) | ![Reconstructed pink](../tests/visual/slider-lens/dark-held.png) |
| Light, blue | ![Native blue](../reference/measurements/slider-lens/blue-light/held.png) | ![Prior blue](slider-before-blue-light.png) | ![Reconstructed blue](../tests/visual/slider-lens/blue-light-held.png) |

## Rendering

The previous shader already displaced a live level-zero Vulkan snapshot. Its single transmitted color had no information about the shape of the incoming light source. The rim relied on a broad second sample and the exterior had the same fitted pink RGB offsets for every accent.

The SDK now forwards the painted segment's exact start, end, center height, half thickness and straight sRGB color. The same data feeds the player timeline and volume control. The material reuses seven unused single-capsule push-constant slots. The pipeline still needs only 128 bytes, one backdrop snapshot and one glass draw. Rebuild SDK consumers because the public Glass struct grew.

* **Transmission** retains the displaced ray fitted to shifted registration bars. Near the steep bevel, two additional samples separate red and blue by up to 0.14 pt each from green. Flat colors yield no rainbow fringe.
* **Internal light** uses distance to the finite rounded emitter. Its contribution fades with distance, weakens on the direct rail image and goes to zero with the fill. The body applies a contrast-dependent transfer and reduces transmission towards the curved sides.
* **Reflection** samples inward along the capsule normal. Grazing incidence concentrates the return at the lip. Ambient tint favors the upper leading facet. Local brightness affects the opposing highlight and keeps it responsive to moving content.
* **Exterior** retains the measured displaced falloff, with background-dependent attenuation, contact shading and a small spill from the same emitter. The ambient component retains the accent even at zero, as in the [native probes](evidence.md). Optical transfer is estimated in display RGB and coverage composites in linear light.

The shader approximates volume and light transport in screen space. Neither the dispersion amplitude nor the precise split between scattering, reflection and shadow has been established by native measurements. The input mapping, focus, accessibility semantics, press animation and capsule dimensions are unchanged. Reduce Transparency still bypasses the lens.

## Measurement

The supplied crops are both 106 × 58. Their backgrounds, accents and rail heights differ. We used them for qualitative inspection and measured the controlled AppKit and Vulkan pair at native 1× resolution, macOS 26.5.2 build 25F84, 320 × 160, active window, regular size, sRGB. The native captures use direct NSSliderCell tracking. The showcase replays pointer presses and drags. The minimum resting probe was set programmatically while Vulkan reached minimum by dragging and releasing. The comparisons measure settled states. They do not validate timing or other display scales.

| Metric | Frames | Before | After |
|---|---:|---:|---:|
| Full-frame mean absolute RGB error | 80 | 0.1646 | 0.0829 |
| Full-frame mean SSIM | 80 | 0.998383 | 0.999145 |
| Thumb mean absolute RGB error | 12 | 6.544 | 4.084 |
| Interior beyond the rail | 12 | 3.420 | 2.265 |
| Perimeter | 12 | 13.299 | 8.712 |
| Lower shadow | 12 | 1.508 | 0.380 |

Error units are 8-bit sRGB levels per channel. Full-frame MAE decreased and SSIM increased on every trial. The 12 supplementary measurements cover the three raised positions at 0%, 50% and 100% on solid backgrounds for each appearance and accent. They use the fixed 25 × 20 held capsule, with its center on the half pixel at 1×. The perimeter is within one pixel of the outline. Off-rail samples are over one pixel inside, above and below the six-pixel rail. Shadow samples span one to ten pixels outside the lower half. These diagnostic regions have no role in acceptance.

**Validation pending.** Only 8 of 80 cases pass every static threshold, the same count as before. The [full reports](../tests/visual/slider-lens/summary.json) retain all 72 maximum edge-distance failures. The largest remaining distance is 7 px at (83,96) in the [light minimum](../tests/visual/slider-lens/light-min/heatmap.png) shadow. Different gradients there cause different edge detections. Local residuals also remain on the brightly colored leading rim. Full-frame SSIM is dominated by the background, and these are calibration data. Other accents, material backdrops and 2× optical appearance need independent captures.

## Reproduction

Use the project Python environment and a Vulkan build with validation enabled. The new blue captures used the existing Swift probe on the 25F84 host. Choose unused capture directories on a Mac with screen capture permission. The probe requires the first positional argument to be the output directory.

```sh
swiftc -parse-as-library reference/measurements/slider-lens/Probe.swift -o build/probe
build/probe build/new-blue-dark -AppleAccentColor 4
build/probe build/new-blue-light --light -AppleAccentColor 4
.venv/bin/python tools/parameter-fitting/slider_shadow.py
.venv/bin/python tests/visual/slider_lens.py --output build/after
.venv/bin/python tests/visual/thumb.py --output build/tracking
.venv/bin/python tools/visual-diff/slider_report.py build/before build/after build/report.html
```

The report command takes two completed capture directories. Save the first run as `build/before` before changing the shader. The checked-in viewer already includes the pre-change frames. The [shadow fit](../tools/parameter-fitting/slider_shadow.py) isolates the exterior on the empty rail. The shader uses a common rounded color response across the two appearances. Its extrapolation to other accents is provisional.

On the test GTX 1650 through NVMTL, the 1140 × 764 dark showcase with Refraction held yielded 40 GPU timestamp samples with median 0.908 ms and p95 0.988 ms. These timings cover the whole frame and one host.
