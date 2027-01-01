# Implementation and validation plan

Target the accessible 26.5.2 (25F84) x86_64 host, SDK 26.5. Keep evidence specific to this build.

1. Audit Downloads, Calculator SDL3 integration, existing ImGui commit and tools. Establish controlled Swift capture and versioned inventory.
2. Standalone C++ library and SDL3 host, custom drawing and hit testing, deterministic physics. Build comparator in parallel.
3. Ordered Vulkan glass passes. Compare checkerboard, then extend probes.
4. Capture and compare button, switch, pop-up, popover, glass. Fix geometry, colors and composition before expanding.
5. Track remaining controls and state coverage individually.
6. Integrate interactive browser, settings, comparison and diagnostics.
7. Collect timing queries, validation logs, objective differences and discrepancies. Never promote untested states.
8. Document reproduction, evidence, API, dependencies and next experiments.

## Checkpoint · 2026-12-20

The reference is still macOS 26.5.2 build 25F84. Preserve this archive when acquiring new builds. Never mix a different build, display scale or substituted font into the same report.

| Milestone | Saved result | Remaining work |
|---|---|---|
| 1 · Audit and native capture | [Swift probe and commands](native.md), [REA inspection and evidence](evidence.md), 244 native stills, toggle and spinner recordings | Obtain true 2× references, accessibility settings, active photo and overlap pairs, open menus and sheets. |
| 2 · Library and tests | [C++ API](architecture.md), custom drawing, semantic records, five-size switches, [editing tests](fields.md), deterministic spring and full-raster evaluator | Improve text shaping, actual IME preedit and host accessibility. |
| 3 · Optical reconstruction | [Measured optical response](glass.md), ordered Vulkan passes, active and inactive models, photographic and overlap trials | Resolve active and inactive edge behavior, stacked plates and moving material response. |
| 4 · First five components | All measured. Only the regular light switch passes static tolerance. Button and pop-up miss at 2 px, popover at 1.414 px, glass at 3 px. | Repeat trigger timing and glyph placement experiments. No primary component is pixel-identical. |
| 5 · Catalogue | [114 tracked entries](component-coverage.json), including subfeatures and provisional in-canvas implementations. Five pass every listed static case, 32 have unresolved validations, 62 have implementations without isolated paired validation and 15 are unimplemented. | Establish native samples for each missing family before assigning new metrics. Coverage includes component features and animation capabilities, so counts are not standalone widget totals. |
| 6 · Showcase | 14 navigable pages, 38 individual samples, comparison browser, live optics and motion controls, appearance and timestamp diagnostics. | Extend sizing and disabled-state controls across more families. Real backing scale depends on the display. File selection uses a caller-supplied model. |
| 7 · Evaluation | [75 static passes, 165 failures, four pending](visual-fidelity.md), [four failed motion gates](motion.md), [15 timed workloads](platforms.md). | Validate Windows, Linux, Apple Silicon, multiple scales and sustained presentation. |
| 8 · Handoff | [Build and usage](../README.md), public API, limitations, evidence, dependencies and reports are stored in the project. | Repeat the audit after any renderer, font or native fixture change. |

### Decisions and reproduction

- Use the existing neighboring Dear ImGui checkout at e0a2f6d or its pinned CMake fallback. Keep the SDL3 and Vulkan host separate from the Swift probe. The library owns neither a platform window nor the user's data model.
- Retain the independent GLSL path. The [Metal format probe](evidence.md) did not establish a complete material or binding contract. No translated shader is linked.
- Preserve deterministic job isolation. Batch capture removed repeated device startup and explicit pool reset resolved a reproducible sampler allocation failure. The optional GPU CTest checks mixed input and texture lifetimes. Four CTests, eleven visual metric tests and three scheduling tests passed. Both SPIR-V modules passed spirv-val for Vulkan 1.1. The README and architecture C++ examples passed syntax checks.
- Keep the [visual suite](../tests/visual/current/report/summary.json) and [switch frames](../tests/animation) separate from unit tests. Successful code tests do not promote a failed comparison. The complete sampled motion archive was reproduced using the final executable.
- Field changes include modifier-aware deletion, selection precedence, vertical preferred position across ragged lines and explicit editing termination. Unverified behavior remains documented.
- The next high-value probes are the same switch transition under repeated captures with shorter initial sampling gaps, paired ink and baseline measurements for the calendar and combo boxes, and sibling glass over single-axis gradients. The active probe must retain key status throughout. The current release and archives contain no measurements of private framework implementation details.

## Sidebar follow-up · 2026-12-20

The [collapsible sidebar](sidebar.md) now drives the showcase navigation. It replaces the opaque rectangle with a live Vulkan panel, a persistent toggle, adjustable width and an interruptible transition. The [native probe](../reference/measurements/sidebar/README.md) and position tests move Sidebar to validation pending. Current inventory totals are five validated within their recorded scope, 33 validation pending, 61 lacking isolated references and 15 unimplemented. The sidebar trajectory report stays separate from the 244 static pairs. Re-rendering the original set reproduced the prior summary exactly. All five CTests passed with GPU tests enabled.

## Pressed slider and switch · 2026-12-21

Implemented [interactive glass thumbs](thumbs.md) on the shared slider and switch. The showcase uses these on all pages. The native archive contains 595 frames from 11 AppKit runs. All 12 phase comparisons pass the SSIM gate and miss the maximum edge-distance gate. The 244 original results are unchanged. All five CTests passed with the GPU test enabled, both shader modules passed spirv-val for Vulkan 1.1, and 15 workloads were remeasured. No Vulkan validation errors appeared. The next comparisons should resolve light halo edges and measure intermediate release frames at multiple scales.

## Popup containment · 2026-12-21

[Shared placement](architecture.md#popup-placement) now keeps menus, nested commands, popovers, tooltips and picker panels in the viewport work area. Six CTests passed, including pointer selection, scrolling, live resize and GPU readback. Inspected showcase captures of the Render stage menu, Actions → Export and Details. Reran all 15 workloads and the 244-case regression. The static summary matched byte for byte. These tests cover MacUI behavior and preserve earlier static comparisons. Native popup placement remains unvalidated.

## System font rendering · 2026-12-21

The [macOS font adapter](architecture.md#geometry-text-and-input) resolves both system weights, bakes glyph masks on demand and preserves fractional positioning in the Vulkan showcase. The [phase sweep](../reference/measurements/font/phase.txt) covers two bitmap densities. The native 1× [regression](visual-fidelity.md) now has 135 passes, 105 failures and four missing baselines. Nine inventory entries meet all their recorded static gates. The 25 cases with higher MAE need more layout work. Seven CTests passed with the validation layer requested, including the new system font test. The Core Text test also passed in Debug. A separate release build with MACUI_CORETEXT disabled passed its five CPU tests and reproduced the previous FreeType label PNG byte for byte. All 15 [GPU workloads](platforms.md) were measured again. Obtain true 2× native frames and study date/time segment spacing, nonregular sizes and line shaping next.

## Embedded fonts, page history and ImGui layout · 2026-12-22

The [SDK example](../README.md#sdk-quick-start) built and ran on the development Mac with Core Text enabled and disabled. The [embedded fonts](dependencies.md#fonts-illustrations-and-captures) now provide the default outside Core Text. The Windows and Linux builds still need native execution. The [paired control](navigation.png) drives independent showcase page and file chooser folder histories. The [layout API](architecture.md#window-relative-layout) supports existing ImGui windows, scrolling children, automatic placement, nested rectangles and the original canvas.

Ten CTests passed including the validation-layer Vulkan run, simulated page history and nested layout. Eight CPU tests passed with Core Text disabled. The [15 workloads](platforms.md) were measured again. The current host exposed only the NVIDIA GTX 1650 via MoltenVK/NVMTL. Both 61ed4ae and this version returned identical RGB pixels for all 244 prior fixtures on that device. The [archived AMD evidence](visual-fidelity.md) remains separate. The added navigation states do not have matched native fixtures.

## WebKit video player · 2026-12-22

Added the [reusable video overlay](player.md), media transfer in the Vulkan glass shader, a deterministic silent scene and optional FFmpeg/SDL playback. Captured native WKWebView controls at five widths. Three full-frame calibration comparisons are pending validation. The next measurement should use identical color-managed media frames, varied imagery, pointer-down and drag recordings, and 2× captures.

All 13 CTests passed with the validation layer requested. A separate macOS build without Core Text or FFmpeg passed nine tests. The NVIDIA host reproduced all 244 preceding static PNGs byte for byte. The [16 workloads](platforms.md) include the new player page. Hidden captures exercised local MPEG-4 and H.264 playback, mute and skip, the glass scrubber, the menu and expanded layout. The physical audio device, OS full-screen transition, interactive file dialog, Windows and Linux still need manual checks.

## Traffic light colors and glyphs · 2026-12-25

Replaced the calibrated-RGB-shifted traffic light fills, translucent double-blended strokes and counter-clockwise zoom triangles in [window.cpp](../src/components/window.cpp) with color-managed sRGB circle, rim and opaque symbol tokens plus fitted stadium capsules and clockwise rounded-corner triangles ([N26](evidence.md)). Vulkan readbacks match the supplied native dark hovered crop to 1.34, 0.18 and 0.95 interior byte MAE across Close, Minimize and Zoom, and [navigation_test](../tests/interaction/navigation.cpp) covers group hover, press darkening, contrast fallback and window actions.

## Switch Liquid Glass refraction, reflection and drop shadow · 2026-12-25

Replaced the flat paraxial switch lens, hardcoded pink rim/resting-thumb constants and borderless dark additive glow in [material.frag](../shaders/glass/material.frag) and [controls.cpp](../src/components/controls.cpp) with convex capsule bevel refraction and RGB dispersion, multi-tap inner dome cushion shading, Beer-Lambert and Fresnel perimeter reflection with a crossing-track meniscus, and a three-part multiplicative elevated drop shadow ([N27](evidence.md), [thumbs.md](thumbs.md)). All 13 CTests pass under Vulkan validation, static switch and accent fixtures remain within static tolerance, all six slider tracking comparisons stay at 0.9979–0.9982 SSIM, and switch tracking edge distance tightens to 1.41–5.39 px across the six 25F84 captures.

## Slider optics and Cinema player · 2026-12-25

Added [N28](evidence.md), two blue capture series and the [matched comparison](slider-optics.md). All 13 CTests passed with Vulkan validation enabled. The six switch replays retained their prior PNGs. Mean RGB error inside the held slider fell from 6.544 to 4.084 across 12 matched positions. The 80 full frames all improved in MAE and SSIM. The one-pixel maximum edge gate still fails on 72. Next measurements should target soft-shadow edges on light backgrounds, rim color at high curvature, other accents and 2× capture.

The showcase opens the [video player](player.md) in Cinema mode. Inline remains the SDK default. Player tests and three WebKit replays ran. Inline numbers are unchanged, with background metadata and text baseline still unresolved. Cinema is based on the supplied still and awaits a matched native player capture.

## Shared glass lighting · 2026-12-26

[Control comparisons](glass-controls/README.md) cover the regular desktop switch, new 4× green diagnostic, glass planes, popover, player and slider. Replayed 244 static captures under validation with 136 passing. Compared with a fresh pre-change run, the two dark saturated glass planes gained passes. The older checked-in report also differed on the unrelated purple prominent button, which reproduced identically on the before and after executables used here. All 13 CTests, 11 visual metric tests and the new 4× switch check passed. Keep switch and general material validation pending. Further work should measure the light switch shadow, contrast-heavy text and live popup backdrops.

## Apple TV desktop overlay · 2026-12-26

Cinema is now the SDK and showcase default. The earlier compact player remains for mini and small frames. Select Inline explicitly in SDK hosts that require WebKit controls. See [player](player.md) and [evidence N30](evidence.md). The desktop player and full-frame fidelity remain pending. The native window capture was black. Next compare matched full-window and pressed-state captures at a known scale, including timeline endpoints, hover, and varied content.

Rebuilt on macOS 26.5.2 and ran 13/13 CTests successfully with Vulkan validation enabled. Replayed all three Inline captures with unchanged results. The fixed-volume replay passed the pixel probes. Checked the demo, upper/lower tracking thumbs, audio menu, mini-player and FFmpeg test movie. The 1140 × 764 dark showcase with the stationary procedural frame on GTX 1650 via NVMTL recorded 76 GPU samples after warmup in 96 frames, median 1.5975 ms and p95 1.6164 ms. These times exclude CPU decoding. Some runs wrote unclassified `[!] ent == NULL` messages. No Vulkan validation VUIDs were reported.

## 2026-12-26 · Desktop playback menus and source adapters

Replayed the supplied Apple TV window and two popup screenshots. Added independent control glyphs, an explicit enter/exit full-screen button and scrollable track menus. Speed and loop are on the picture context menu. [N31](evidence.md) documents the reference limits. The [window and menu reports](player.md#tv-measurements) remain pending. Further comparisons need a known scale and build, pointer-free open menus, additional pages and moving backgrounds.

[TrackProvider](../include/macui/player_tracks.hpp) now supplies live menu snapshots, stable selection IDs and optional timed captions. Legacy fields still work when detached. The silent demo, FFmpeg player and nonplaying reference each use an independent adapter. External providers can reject a switch or update menu contents while open. The FFmpeg adapter supports switching local audio streams and single-line embedded text. Random seeks use a limited preroll.

Rebuilt with FFmpeg and ran 14/14 CTests successfully with Vulkan validation enabled. The player test covered dynamic lists, disabled and rejected actions, cue time, detach and full-screen controls. The movie tests exercised MP4 and Matroska switching and subtitle cues with dummy audio. The published example and FFmpeg-free showcase page passed C++20 syntax checks. The provider migration preserved the desktop, open-menu and full-screen captures byte for byte. The volume and three Inline replays retained their previous scores. At 1140 × 764 on GTX 1650 via NVMTL the stationary demo measured median 1.7203 ms and p95 1.8246 ms over 76 GPU samples in 96 frames. This excludes decoding. No Vulkan VUIDs appeared in the capture logs. Unclassified `[!] ent == NULL` messages persist.

## 2026-12-26 · Sidebar optics, interactive gallery and track menu padding

The [Sidebar Glass page](sidebar.md) draws a draggable gallery, primary-color swatches and a photograph in the real dashboard viewport. It accepts wheel input, presets, slider and timed playback. The [native overlay captures](../reference/measurements/sidebar/spill) and [shader fit](../tools/parameter-fitting/sidebar_spill.py) separate nearby tint from content crossing under the glass. See N32 and the [18 calibration cases](../tests/visual/sidebar/current/metrics.json). The remaining discrepancies are strongest in the overlap and rim. Further work should measure isolated edge spread on additional backgrounds and high-density displays.

Short track menus now have 5 pt on both sides and below the final row. Both measured scrolling menus reproduced their previous images byte for byte. The first test run encountered a full disk. After freeing regenerable objects in older local build trees, the validation-enabled suite passed 15/15, including the real ImGui drag, wheel, reset and playback test. SPIR-V validation passed. No validation VUID appeared in dashboard or sidebar capture logs. The default dark dashboard at 1140 × 764 on GTX 1650 via NVMTL recorded 76 GPU samples in 96 frames with median 0.9953 ms and p95 1.0158 ms.

## 2026-12-26 · Player hover alignment

Grouped desktop player buttons now center the hover and icon on a common end cap while retaining full-width hit cells. [N33](evidence.md) records the calibration. All 15 CTests passed, including clicks on either side of the subtitle/audio boundary. The Vulkan hover test verified both 36 px footprints and unchanged neighboring pixels. Resting tv-wide was byte-identical and volume and menu metrics were unchanged. Glyph rasterization and panel edges remain provisional.

## Detail header modes · 2026-12-27

`scroll` accepts a movable, opaque or blurred [ScrollHeader](scroll-edge.md). Laboratory → Scroll Edge exercises the real history controls, manual and automatic scrolling, switching modes, and return to top. CTest passed 16/16 including the new scroll-edge interaction test and the Vulkan navigation sequence. The 18 paired AppKit and Vulkan chart captures meet SSIM and median color targets. Only the two rest cases pass the edge gate. Continue with native 2× captures, other toolbar heights, inactive windows and fine stripe response.

## Toolbar shadow follow-up · 2026-12-27

[N35](evidence.md) documents a clipped navigation shadow and the material fade fix. The light and dark toolbar captures now show a maximum 1/255 step under the middle of the navigation capsule. All 16 tests passed. The chart-only comparison now has minimum SSIM 0.99448 across the 18 cases. The prior high-frequency edge discrepancy remains open.

## Uniform canvas follow-up · 2026-12-27

[N36](evidence.md) adds a regression for a full-width brightness band that was independent of the navigation shadow. The flat test region is uniform in light and dark. All 16 CTests passed. Keeping the document color fixed trades off the native AppKit dark neutral lift, so the resting dark chart now misses the color gate. The current chart metrics and screenshots supersede the previous toolbar results.

## Emscripten and WebGPU · 2026-12-27

The [desktop and web CMake presets](../CMakePresets.json) built on the reference host. All 16 desktop tests passed with GPU tests enabled. The [browser smoke test](../tests/web/smoke.cjs) passed on Chromium with SwiftShader, including search, scrolling and the archived comparison viewer. WKWebView returned no WebGPU adapter. Hardware browser performance, platform coverage and WebGPU pixel comparisons remain open. See [the renderer and test notes](webgpu.md).

## Browser compatibility · 2026-12-27

Compared the pinned upstream ImGui WebGPU example against the showcase with and without an adapter. Added automatic WebGL 2 and software fallback and explicit renderer selection. [Renderer notes and test matrix](webgpu.md) include the local Safari check, simulated mobile view, software cost and outstanding hardware tests. The 16 desktop tests passed again.

## Borderless showcase and sidebar overflow · 2026-12-28

The [sidebar](sidebar.md) now holds the window controls, a fixed search field and a pinned MacUI footer. The optional ScrollFooter shares the scroll header's blur policy. The portable text path uses light hinting, fractional advances and pixel-aligned masks. See N37 and N38 in [the evidence ledger](evidence.md).

All 16 desktop tests passed, including GPU capture with the Vulkan validation layer. A local SDL host replay exercised zoom from 1140 × 764 to 1859 × 1050, restore, minimize and close. The 18 existing detail-edge chart metrics matched the archived report byte for byte. Only one chart meets every threshold. The separate light-spill fixture ranged from 0.9781 to 0.9999 SSIM. Neither fixture measures the new sidebar overflow treatment. Chromium smoke tests exercised inert lights, collapse, scrolling and last-row selection on WebGPU, WebGL 2 and software.

The sidebar search field now draws in the pinned header after the blur pass. The search icon and placeholder retained the same visible bounds at 0, 30 and 40 pt scroll offsets in the 1140 × 764 dark Controls capture. The 16 desktop tests passed again. In Chromium WebGPU, the smoke test scrolled to Appearance, clicked the original search position and navigated to Buttons by typing and pressing Enter.

Search now starts 46 pt below the window top, with a 12 pt gap after the traffic lights. List content starts at y 82. The macOS showcase alone links AppKit and QuartzCore for the window mask and shadow. The desktop test suite passed after the layout change. See N39 in [the evidence ledger](evidence.md).

## Dialogs, 2026-12-29

Replaced the fixed dialog box with wrapped, content-sized presentations and a shared embedded preview. The Dialogs page now includes five presentations, four backdrops and the global accent palette. Regular primary actions track that palette, destructive actions retain red and Cancel remains neutral. See [the comparison and replay instructions](dialogs.md). The desktop suite passed 16/16 with validation enabled. Chromium WebGPU exercised an accent change, opening a popup and Escape. All four 1× confirmation panels exceeded 0.99 SSIM. Maximum edge errors remain above tolerance, with additional color error on dark stripes. Cross-platform typography, other sizes and presentation transitions need independent validation.

## Dialog motion, 2026-12-29

The shared dialog and inline preview use the measured confirmation entrance, overshoot, contraction and fade. Button responses release input immediately. Submit the same ID on subsequent frames to complete the fade. The [native and Vulkan replay](../tests/visual/dialog/motion.webp) shows both transitions. The desktop suite passed 16/16 including 30, 60, 120 Hz, variable time steps, interruption and Reduce Motion. Static scores were unchanged at rest. Chromium exercised the WebGPU, WebGL2 and software paths. See [N41](evidence.md) for scope.

The input-frame retest found a one-frame delay in both directions. The popup and preview now start moving on the event frame. The 35-frame Vulkan comparison includes the release frames and reports both submission and estimated display timing. All 16 desktop tests passed again and the static comparisons were unchanged. See [N42](evidence.md).

## Borderless desktop corners, 2026-12-29

The showcase requests DWM corners on Windows 11 and uses X Shape or an antialiased Wayland mask on Linux. See [platform behavior](platforms.md#borderless-showcase). Zig 0.14.1 cross-compiled the SDL host and platform adapters to x86-64 Windows and Linux object files. Both new shaders passed spirv-val. A temporary Vulkan test host on macOS exercised swapchain recreation with postmultiplied alpha and tested both shader blend modes by framebuffer readback. Maximum alpha error against analytic coverage was under one 8-bit step at radii 5, 12 and 24 px. The unit test checks region coverage, symmetry and reset. Native Windows and Linux linking, composition, display scaling and input passthrough still need on-device checks.

## Icons

The [Icons showcase page](icons.md) links Forma drawings to project uses, with filtering, copy actions and a flush glass inspector. The supplied Forma family carries a copyright notice. Distribution rights still require confirmation. Native lookup is confined to the inventory probe. Use `python3 tools/icons/index.py --check` on 25F84 to check for drift.

The [sidebar](sidebar.md) supports a trailing overlay with the detail layout preserved. Pointer occlusion runs across MacUI glass surfaces and opaque fallback paths. Tests cover overlapping and clipped surfaces, the merged neck, arrows, foreground interaction and dismissal. Exact right-pane material fidelity remains unverified.

### Forma Symbols

The [icon library](icons.md) embeds the five supplied TrueType faces, 799 canonical names and 208 aliases. The sidebar, window grip, glass transport and player use the same renderer as the catalogue. The desktop suite passed 20/20, including all 11,985 weight and size rasterizations. A separately installed SDK consumer drew a Medium speaker. The Chromium WebGPU test switched from Regular to Bold, checked the copied C++ calls, and searched by code point and project use. [Measurement notes](evidence.md#forma-symbols-100) record the difference from the old player glyphs. Windows, Linux and other browsers still need native checks.

### SVG comparison (historical)

The earlier local showcase could switch between Forma and the supplied SF Recreate SVG tree at all five weights. The public image pack API, icon file picker, drop import and command-line loading have been removed. The desktop icon test checks both editions when the local reference tree is available. See [setup and scope](icons.md#build-and-installation).

### Artwork-only catalogue

Forma 1.0 used one set of 799 icons across both editions. The [index test](../tests/unit/icon_index.cpp) checks unique names, resolvable artwork, category membership and all 154 project uses. The macOS research snapshot is no longer embedded in the showcase.


### Paired Forma 2.0 system edition (historical)

The [local reference target](icons.md#build-and-installation) previously embedded the updated five TTFs and 42,665 SVGs from the adjacent SF Recreate system build. Both views used the same 8,533 names and preserved weight and selection when switching. All previously missing SF Symbols now have paired artwork. CI and the installed SDK initially kept the parametric 799-icon family because the updated fonts and SVGs contain system artwork. Desktop CTest passed 20/20. The portable icon tests and the installed SDK consumer passed independently. See [measurement details](evidence.md#forma-symbols-200-and-paired-svgs).

The Chromium WebGPU [clipboard test](../tests/web/icons.cjs) found `zzz` by U+F0854, copied the original Bold SVG, and returned to its Bold C++ call without losing the selection. Project use searches also passed. Native Windows and Linux builds remain untested for this edition.

### Embedded Forma catalogue (historical)

The local catalogue now uses the five Forma 2.0 TrueType faces for all 8,533 names. The source switch and XML copy action have been retired. Name and C++ copying remain available. An import with only the TTFs and catalogue JSON from SF Recreate reproduced the full build inputs. The [regression check and size comparison](evidence.md#embedded-forma-catalogue) cover the unchanged glyph output and the smaller desktop and WebAssembly binaries. See [build options](icons.md#build-and-installation) for the local and portable targets.

### Full catalogue in the SDK and both showcases

The standard `macui` target now contains 8,533 Forma Symbols in five weights. Desktop, web and installed SDK consumers all use the same catalogue. The original 799 assignments are preserved. A separate reference build and an external SF Recreate directory are no longer required. See the [SDK example and catalogue](icons.md).

Local verification covered the macOS desktop tests, an independent consumer of the installed Release SDK and Chromium WebGPU. The [render comparison](evidence.md#full-catalogue-in-the-sdk) covers all five weights. Native Windows, Linux and hosted build jobs remain unverified. No deployment was performed.
