# Detail pane headers

Open **Laboratory → Scroll Edge** or run `./build/showcase --page "Scroll Edge"`. Scroll the list manually or press **Play**, then **Pause**. Switch modes at the same position using the footer. **Top** restores the toolbar if it has scrolled away. The history keyboard shortcuts continue to work while the toolbar is offscreen.

| Mode | Behavior | Example |
| --- | --- | --- |
| `HeaderMode::ScrollWithContent` | The whole header, including the title and history controls, travels with the document. | [Scroll](scroll-edge-scroll.png) |
| `HeaderMode::Opaque` | The toolbar stays pinned. The document is clipped at its lower edge. | [Opaque](scroll-edge-opaque.png) |
| `HeaderMode::Blur` | The toolbar stays pinned. Artwork and text soften underneath it and regain contrast below it. | [Dark](scroll-edge.png) · [Light](scroll-edge-light.png) |

![Blurred artwork behind the fixed navigation controls](scroll-edge.png)

## Using the SDK

Use one persistent `ScrollState` per page. The viewport includes the toolbar. Include its height once in the document height and leave the same amount of space above the first row. The SDK positions the foreground and clips header interaction to the bar. In Blur mode foreground drawing is clipped to the pane so shadows can extend below the bar. Switching modes requires no reset.

```cpp
#include <macui/views.hpp>

void libraryPage(MacUI::Context& ui, MacUI::Rect pane,
                 MacUI::ScrollState& state, MacUI::HeaderMode mode) {
    constexpr float top = 54, rowHeight = 36;
    const auto canvas = MacUI::rgb(ui.theme.dark ? 0x1e1e1e : 0xffffff);
    ui.fill(pane, canvas);
    MacUI::ScrollHeader header{top, mode, canvas, [&](MacUI::Rect bar) {
        ui.text(bar.relative({20, 0, bar.w - 40, bar.h}), "Library", 19);
    }};
    MacUI::scroll(ui, "library", pane, top + 50 * rowHeight, state,
        [&](float offset) {
            for (int i = 0; i < 50; ++i) {
                auto row = pane.relative({20, top + i * rowHeight - offset,
                                          pane.w - 40, rowHeight});
                ui.text(row, "Track " + std::to_string(i + 1));
            }
        }, header);
}
```

If a host already draws a fixed toolbar after the scroller, leave the last field empty. For a 36 pt history control with 9 pt margins, append `MacUI::ScrollHeader{54.f, MacUI::HeaderMode::Blur, canvas, {}}` after the body lambda. Keep the background color consistent with the document canvas. To move the toolbar with the document, put its drawing code inside the header callback and use the supplied rectangle. The callback is skipped once it leaves the viewport.

Existing calls without a header retain the ordinary scroll view. The two fixed modes reserve the same space for the scrollbar and exclude covered rows from pointer input. Blur uses an opaque fallback with Reduce Transparency, Increase Contrast, or no registered glass callback. The scroll offset drives the effect directly, including with Reduce Motion.

## Rendering and measurements

The [AppKit probe](../reference/measurements/scroll-edge/Edge.swift) uses a split view, a transparent scroll view, a unified toolbar and a 28 pt top accessory with the soft edge style. The 52 pt toolbar plus the accessory put the resting document origin 80 pt below the window top. The header and the 28 pt transition below it have separate roles. The transition length was measured from the recovered contrast of the chart.

The [Vulkan fragment shader](../shaders/glass/material.frag) samples the current frame after painting the document and before drawing the title and buttons. The scroll edge uses its own response in the ordered material pipeline. It reuses the backdrop mip chain, combines three spatial scales, and fits separate black and white responses in display code values. The sampling radius and the contribution of wider filters grow continuously as pixels approach the toolbar. The shader attenuates differences from the caller's canvas color. Equal source and canvas colors therefore produce the same value throughout the transition. Both the blur and contrast response reach zero 28 pt below the header. No extra backdrop pass runs at the top or in Scroll and Opaque modes.

The [transfer fit](../tools/parameter-fitting/scroll_edge.py) uses the 128 pt capture. The 2, 4, 8 and 16 px stripes informed the sampling weights. These are empirical choices. The captures do not reveal Apple's shader implementation.

### Reproduction

Run from the repository root on a 1× display. For fresh native captures use a new output directory on macOS with screen capture access. Keep the probe window active. The program checks key-window status and records actual scroll origins.

```sh
mkdir -p build/edge
swiftc -parse-as-library -target "$(uname -m)-apple-macosx26.1" \
  reference/measurements/scroll-edge/Edge.swift -o build/edge/probe
build/edge/probe build/edge/new-dark --dark
build/edge/probe build/edge/new-light --light
```

These commands use the archived native inputs and the current showcase binary.

```sh
.venv/bin/python tools/parameter-fitting/scroll_edge.py
.venv/bin/python tests/visual/scroll_edge.py
```

The second command regenerates [metrics](../tests/visual/scroll-edge/metrics.json) and [dark](../tests/visual/scroll-edge/dark.png) and [light](../tests/visual/scroll-edge/light.png) comparisons. Each image stacks the native chart, Vulkan output and 8× absolute difference. Use `--require-tolerance` to fail the command when any chart misses a gate. Use `--reuse` to analyze the existing Vulkan captures again.

### Toolbar shadow

| Before | After |
| --- | --- |
| ![Clipped history shadow](../tests/visual/scroll-edge/header-light-before.png) | ![Gradual history shadow](../tests/visual/scroll-edge/header-light.png) |

The foreground and backdrop use separate clipping bounds. The shadow under the arrows can fade into the scrolling page. The backdrop response also tapers smoothly to the original pixels at the end of the effect. The [Music crop](../reference/measurements/scroll-edge/toolbar/music.png) is a qualitative reference.

The visual test enters Scroll Edge from Buttons, starts playback and captures frame 36 in each appearance. It checks the channel change directly below the navigation capsule on the two rows straddling the header boundary. This catches foreground clipping that the AppKit material chart alone cannot reveal.

### Uniform canvas

| Before | After |
| --- | --- |
| ![Light band](../tests/visual/scroll-edge/canvas-light-before.png) | ![Light canvas](../tests/visual/scroll-edge/canvas-light.png) |
| ![Dark band](../tests/visual/scroll-edge/canvas-dark-before.png) | ![Dark canvas](../tests/visual/scroll-edge/canvas-dark.png) |

At frame 323, a blank patch to the right of the title spans the transition without crossing any row dividers. The visual regression checks all 10,200 pixels against the declared paper color in each appearance. The maximum channel error is zero. To reproduce with a custom theme, set `ScrollHeader::background` to the same color used to fill the document.

### Scope and discrepancies

On macOS 26.5.2 (25F84), the comparison covers the full 720 × 111 px pattern region, x 370–1089 and y 1–111, excluding the window frame. Both rasters are 1140 × 764. The comparator converts embedded display profiles to sRGB and never resizes. The chart measures the material. It does not assess the native title, window chrome or the demo artwork.

Across 18 captures, SSIM was at least 0.9920 and median ΔE2000 at most 1.192. Only the light resting chart passed all gates. The flat dark canvas stays at RGB (30,30,30) in the probe. AppKit lifts it to (33,33,32) at rest, so the resting dark chart now misses the color target. In the two-pixel stripes, some detected edges have no nearby counterpart. At 128 pt scroll the largest nearest-edge distances occur at x 866–867, about 30 px from the nearest detected counterpart. This metric does not measure toolbar displacement. The largest channel difference across the set is 19/255. The effect remains provisional, especially for fine patterns, other toolbar heights, other scales and inactive windows.

The 1140 × 764 dark demo on the GTX 1650 via NVMTL measured median GPU frame times of 0.828 ms with Blur, 0.737 ms with Opaque and 0.653 ms with Scroll. These are single 146-frame offscreen runs with 126 GPU samples per mode, including the rest of the dashboard. Reproduce with `./build/showcase --page "Scroll Edge" --click Blur --click Play --appearance dark --frames 146 --output build/edge/Blur.png`, substituting each mode name.
