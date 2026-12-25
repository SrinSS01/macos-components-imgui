# Glass reconstruction and evidence ledger

The target is the default NSGlassEffectView, active on macOS 26.5.2 (25F84), scale 1, in a 320 × 160 point window. The control starts at (60,44), measures 200 × 72 points, and requests a 24 point radius. See [the reference app](../reference/native-macos-app/Reference.swift), [the light probes](../reference/screenshots/optics) and [the dark probes](../reference/screenshots/dark/optics). Each probe includes capture metadata. Only the comparison tools read native pixels.

See the [current cross-control comparisons](glass-controls/README.md) for changes to rim lighting, reflection and shadow after these initial fits.

## Evidence

- G1, documented qualitative behavior. Apple's [Meet Liquid Glass, WWDC25](https://developer.apple.com/videos/play/wwdc2025/219/) discusses lensing and flex at 1:29, environment-dependent tint, shadows and scattering at 6:00, and geometry-dependent highlights and accessibility in the chapter at 10:31. These statements motivate visual experiments. They disclose no shader constants.
- G2, observed. On uniform 8-bit black, medium grey (128), and white, light centers read 174, 213 and 252 in all channels. In dark mode they read 28, 60 and 89–90. Pure red produces (255,159,159) and (161,10,10). Blue produces (168,168,255) and (22,22,174). These establish distinct responses to luminance and chroma. The light top rim on black at x=150 is 212 at y=44 and 176 at y=45. It changes across the width, rising toward the upper left and lower right.
- G3, inferred. The [fit script](../src/materials/fit.py) uses Pillow, NumPy and SciPy. From the repository root run `.venv/bin/python src/materials/fit.py`. The light black-background antialias fringe gives an effective generalized corner radius of 29.91 and exponent 2.645 under this model. For exterior pixels of white-background captures, the best Gaussian convolution among offsets 6 through 9 has y-offset 8, sigma 17.16 and opacity 0.114 in light appearance, sigma 17.00 and opacity 0.061 in dark appearance. The shader evaluates a logistic edge profile to limit cost, so these fit residuals do not describe final GPU output.
- G4, inferred. Joint robust least squares over horizontal, vertical, red/green and checkerboard probes fits inward displacement to `amplitude * max(0,1-depth/width)^exponent`, with depth measured from the inside edge. Results are approximately 43.96, 23.73 and 3.84, respectively. The fitted direction mixes the normalized local position and the vector away from a rounded-rectangle skeleton with weights 0.463 and 1 for the local x and y contributions. The fit uses the interior band 1.49–21 pixels deep where displacement is observable and omits the specular rim for this parameter estimate. The full-frame regression includes the rim, shadow, and every other pixel.
- G5, provisional. Near the center the checkerboard edge spreads over about four physical pixels. Contrast falls from 44 red codes to about 35 as the distance from the border grows. The material combines a mip sample with a broader four-tap scattering estimate and modulates the chroma term. Center, highlight and shadow responses are empirical approximations. The corner and lens fits extrapolate from a single aspect ratio. Dark rim color, arbitrary backgrounds, other radii, scales, tint, union strength, optical response to press and accessibility behavior need independent measurements. This is a calibration set. Checkerboard accuracy alone does not establish generalization. No private compositor code, extracted shader, internal reflections, or assumed Fresnel model is used.

## Runtime

- Construct one `MacUI::GlassRenderer` with a compatible load-and-store render pass for one opaque, single-sample BGRA8 or RGBA8 UNORM target containing sRGB bytes. Both endpoint layouts must be `COLOR_ATTACHMENT_OPTIMAL`. The target must support transfer source usage. The matching UNORM image format must support optimal tiling, linear filtering, sampled reads and both blit directions. Unsupported configurations throw.
- Record `draw` outside any render pass on the graphics queue. End the previous color pass, record the glass, resume with LOAD and restore the caller's pipeline and state. Use a fence-protected frame index below 8. Keep the extent fixed within a frame. Release the renderer before destroying the device and after outstanding work completes. Pipeline, sampler, descriptor pool and layouts live for the renderer's lifetime. Each used frame index owns a resizable device-local snapshot and one descriptor set.
- Copy the clipped, padded union bounds into a UNORM snapshot of sRGB bytes. Raw texel transfer preserves the bytes. Build only the required mip levels with filtered blits in the measured display transfer domain. The scattering and pigment transfer use display-domain responses fitted to G2 and G5. Tint and coverage composite in linear light and the fragment returns opaque encoded color. Backdrop precision is 8-bit sRGB, shader arithmetic is float32. No GPU readback occurs here.
- The primary and optional secondary bounds use a smooth minimum, so geometry can approach, merge and separate. For independent overlapping layers call draw in painter order. A transfer barrier synchronizes each new snapshot with the previous draw. The shader sees prior content, including earlier materials. There is one snapshot refresh per submission. Horizontal and vertical clip extents restrict output only, allowing light from outside the clip to contribute. The API accepts physical pixel geometry. Optical parameters use points times scale. The shader limits the mip pyramid to six levels and rounds its filter selection to the nearest mip, so continuously animated blur can show steps.
- Set `debug` to 1 for the original backdrop, 2 for coverage, 3 for displacement, 4 for scattering or 5 for rim strength. Set it to 0 for compositing. `lens` changes displacement and depth together, `blur` sets the sample footprint, `rim` controls width, and `shadow` sets light opacity. `opaque` suppresses background transmission. `press` takes a normalized deformation amount. `tint` takes straight sRGB color and a strength in [0,1].

The CMake target embeds GLSL compiled by glslang and invokes spirv-val when installed. Validation of generated SPIR-V, successful pipeline creation, and matching captured pixels are separate checks. Refer to the project fidelity report for actual comparisons.

## First comparison

The full-frame comparator measured the following checkerboard residuals on the initial 25F84 MoltenVK run. The edge gates fail in both appearances. Errors include localized differences in rim tint and the positions of bent edges. At x=152, y=44, for example, the light sample is (232,249,255) in the native capture and (244,253,255) in the reconstruction.

| Appearance | MAE, byte levels | SSIM | Median ΔE00 | Maximum edge deviation |
|---|---:|---:|---:|---:|
| Light | 0.615 | 0.997523 | 0.300 | 3.000 px |
| Dark | 0.585 | 0.996824 | 0.212 | 2.236 px |

## Inactive windows and photographic transfer tests

On 2026-12-20 the same 25F84 Mac supplied [14 light](../reference/screenshots/inactive/optics) and [14 dark](../reference/screenshots/inactive/dark/optics) inactive window probes. The first eleven in each appearance repeat the active optical tests. The remaining three show a CC0 coffee photograph, overlapping sibling NSGlassEffectViews over checks and overlapping siblings over the photograph. The second plate at [150, 72, 136, 64] has radius 22. The primary fixture stays fixed. The comparison includes every pixel. Active photo and overlap captures could not retain key-window status.

**G6 · Observed.** Inactive black and white centers were 172 and 247 for light mode and 33 and 99 for dark mode. Top rim and center agreed on each solid gray probe. The exterior below the plate had zero range. The checkerboard interior red-channel 5th-to-95th percentile span was 27 in light and 25 in dark. These observations support a distinct inactive appearance with suppressed highlight and shadow.

**G7 · Inferred.** The [fit script](../tools/parameter-fitting/inactive.py) regresses RGB output against two orthogonal gradient coordinates. Channel differences give chroma coefficients 166.794 and 166.627 in byte units. The four diagonal taps around checker centers average both colors. Their combined response is mixed with the displaced fine sample using measured fractions 0.38006 and 0.37276. The initial trial treated the diagonal taps as an inverse pattern, overestimating the fine contribution. See [fit output](../reference/measurements/inactive.txt). Toggle Active glass appearance in the showcase Appearance page, or set `theme.active` in the application. A standalone `Glass` can set `inactive` directly.

**G8 · Observed and inferred.** Alternating columns of 0 and 238 under light active glass produced a center of 210. The previous linear mip filter predicted 227. Applying the measured neutral transfer to an encoded mean of 119 predicts 210.4. The revised snapshot uses filtered UNORM mip levels for pigment sampling. The shader decodes the source for linear-light coverage and tint operations. This models an observable transfer and does not establish Apple's filtering implementation.

| Trial on the same 244 pairs | Inactive optics passing out of 28 | Inactive mean absolute error in byte levels | All static passes |
|---|---:|---:|---:|
| Original active response for both window states | 4 | 3.774 | 65 |
| Inactive transfer and first scattering estimate | 13 | 1.727 | 74 |
| Corrected checker contribution and encoded mip filter | 15 | 1.281 | 75 |

The [per-case comparisons](../tests/visual/results/materials.json) include regressions. Active light stripe MAE fell from 5.062 to 0.829 while the maximum edge deviation increased from 1 to 1.414 px. It now fails. The active light checker MAE rose from 0.615 to 0.659. The photograph and overlapping plates were outside the parameter fit. All six miss the full-frame gates. In particular the foreground shows stronger local contrast and a visible contribution from the lower plate edge where the native sample is smoother.

| Inactive light siblings | Native | Vulkan | Difference |
|---|---|---|---|
| Over photograph | ![Native](../reference/screenshots/inactive/optics/photoOverlap/glass.png) | ![Vulkan](../tests/visual/current/vulkan/inactive/optics/photoOverlap/glass.png) | ![Difference](../tests/visual/current/report/inactive/optics/photoOverlap/glass/heatmap.png) |
