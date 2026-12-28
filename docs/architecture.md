# MacUI integration and rendering

MacUI is a C++20 immediate-mode library. The host owns the platform window, Vulkan device, Dear ImGui context and application data. A persistent `MacUI::Context` draws an entire UI layer, tracks animations and records interaction semantics. The showcase is one host implementation. None of its code, the Swift reference app or the reference images are inputs to the library.

## CMake and ownership

For a separate host with its own executable target, add the repository as a subdirectory. The root configuration locates SDL3, Vulkan, FreeType and PNG, then uses the pinned Dear ImGui checkout or a matching `IMGUI_DIR`. A host that already builds Dear ImGui should consolidate the builds to avoid duplicate global state.

```cmake
add_subdirectory(macos-imgui EXCLUDE_FROM_ALL)
target_compile_features(my_app PRIVATE cxx_std_20)
target_link_libraries(my_app PRIVATE macui)
```

| Target | Responsibility |
|---|---|
| `imgui` | Pinned Dear ImGui core, FreeType adapter, SDL3 input and Vulkan submission backends. |
| `macui_glass` | Standalone Vulkan renderer with embedded SPIR-V. No Dear ImGui draw calls or window-system requirements. |
| `macui` | Controls, fields, pickers, views, semantics, animation and a draw-list interface to glass. Publicly links the preceding targets. |
| `showcase` | Owns SDL, Vulkan presentation, callbacks, timestamps, PNG I/O, dashboard and the deterministic fixture runner. |

The root configuration currently requires PNG even for library-only builds. Only the showcase links the PNG target directly. The public `Context` API contains Vulkan types through `glass.hpp`. It does not create a device or queue.

## Example with ordinary controls

Keep one instance of this struct across frames. Call `frame` after the platform and renderer backends start their frames and after `ImGui::NewFrame()`. Then call `ImGui::Render()` and submit its draw data. The example does not need the material callback.

```cpp
#include <macui/field.hpp>
#include <macui/selection.hpp>
#include <macui/tokens.hpp>

struct Preferences {
    MacUI::Context ui;
    std::string name;
    bool enabled = true;
    float gain = 0.5f;
    int route = 0;

    bool frame(double now) {
        ui.theme.accent = MacUI::rgb(MacUI::accents[0].srgb);
        ui.begin(now);
        ui.fill({0, 0, 420, 234}, MacUI::rgb(0xeeeeee));
        MacUI::field(ui, "name", {20, 20, 240, 24}, name,
                     MacUI::Field::Text, "Profile name");
        ui.text({20, 64, 180, 24}, "Enable audio");
        ui.toggle("audio", {206, 64, 54, 24}, enabled);
        ui.disabled = !enabled;
        MacUI::slider(ui, "gain", {20, 108, 240, 16}, gain);
        ui.menu("route", {20, 144, 160, 24}, {"Speakers", "Headphones"}, route);
        ui.disabled = false;
        bool apply = ui.button("save", {20, 188, 84, 24}, "Apply",
                               MacUI::Style::Prominent);
        ui.end();
        return apply;
    }
};
```

- `begin` takes **absolute seconds**, opens a single undecorated, background-free root at the origin and clears the semantics vector. Pair it with `end` once per frame. Its root ID is fixed. The current host assumes one viewport, one submission thread and a single active ImGui context.
- Rectangles use logical coordinates measured from the top left. The caller supplies positive dimensions and layout. `sizes` in [tokens.hpp](../include/macui/tokens.hpp) records the measured **Continue** button. Other labels and controls need their own dimensions. `theme.size` is a scaling factor used by selected drawing paths, not a layout manager.
- Keep IDs constant when text changes. Use `ImGui::PushID` and `PopID` around repeated rows with distinct application keys. `Context::hit` registers an invisible navigation target and emits role, name, bounds, focus and disabled state. Custom code paints the entire control. Enable `ImGuiConfigFlags_NavEnableKeyboard` for keyboard traversal.
- Most editable controls update the argument passed by reference and return a change flag. Buttons return activation. Switches return a committed value change. `menu` reports a chosen item, which can include reselecting the current entry. `ui.disabled` persists until restored. A control can normalize its input index even when untouched.
- The public `semantics` vector is a per-frame observation surface. Read it after submitting the widgets. Its storage can move as widgets append records. It lacks platform accessibility tree registration, assistive actions and announcements. The host must supply system preference values. Contrast, opacity and motion flags affect some paths, with incomplete state coverage.

## Window-relative layout

Use one of these two scopes at a time per `MacUI::Context`.

- For the existing canvas, `begin(seconds, callback)` owns the fullscreen ImGui window and `end()` closes it. Existing rectangles remain screen coordinates.
- For an existing ImGui window, call `beginInWindow(callback)` inside a successful `ImGui::Begin` or `ImGui::BeginChild`. It borrows the current draw list, clip and ID stack, and uses ImGui time. Call `end()` before switching windows or ending the host. It leaves window ownership with the host. Multiple sequential attachments share a single frame clock and semantics list. Use distinct IDs or ImGui ID scopes when repeating a component.

The [README example](../README.md#3-draw-controls-in-an-imgui-window) uses implicit layout. The label, regular toggle, button and slider overloads call `ui.next(width, height)`. This reserves space once using the current ImGui cursor. Width zero fills the available width. Negative width leaves that much space on the right. Item spacing, groups, indentation, columns and `ImGui::SameLine()` follow the host layout. Use `ImGui::SetNextItemWidth` for the short slider overload. For any other component, pass `ui.next(...)` as the rectangle.

```cpp
auto row = ui.next(0, 36);
ui.text(row.relative({0, 6, 120, 24}), "Notifications");
ui.toggle("notify", row.relative({row.w - 54, 6, 54, 24}), enabled);
```

For a fixed position `ui.local({x, y, w, h})` resolves from the cursor captured at attachment, including scrolling and any preceding widgets. A rectangle's `relative` method resolves from its top left. Neither reserves space or introduces a new clip. Use `next` to reserve a parent region for scrolling or auto-sizing. Recompute placements each frame. All helpers return logical screen points shared by drawing, hit tests, semantics and popup anchors. For glass, pass the resulting x, y, w and h to `ui.glass` with a registered callback. The callback receives scaled physical pixels and the current clip.

In attached windows and after the first `next` in the canvas, [Context::hit](../src/core/context.cpp) uses the pinned internal ImGui `ItemAdd` and `ButtonBehavior` functions to register each hit rectangle without moving the cursor again. Explicit canvas controls keep their original InvisibleButton path until flow layout begins. Popup windows use their own registration and scroll extent. Recheck [layout tests](../tests/interaction/layout.cpp) when upgrading ImGui.

## Widget contracts

| Header | Usage and limits |
|---|---|
| [ui.hpp](../include/macui/ui.hpp) | Text, rectangles, outlines, custom item registration, buttons, switch, pop-up selection, popover drawing and material submission. The popover is a shape and label. The caller controls its visibility. A style alone does not install default Return handling or destructive-action policy. |
| [selection.hpp](../include/macui/selection.hpp) | Check states are 0 off, 1 on and 2 mixed. The radio option selects one item. The caller enforces exclusivity. Slider, progress and capacity use fractions from 0 to 1. The stepper edits an integer. Segments choose an index. The activity phase uses the context clock. |
| [field.hpp](../include/macui/field.hpp) | Pass valid UTF-8 in an owned string. Editing tracks byte offsets at code-point boundaries and supports selection, clipboard, scrolling and caret placement. Secure mode hides glyphs, skips copy and cut, and omits the semantic value. The caller still owns plaintext. Numeric mode permits intermediate edit states. Parse and validate on commit. |
| [pickers.hpp](../include/macui/pickers.hpp) | Gregorian year, month and day, or 24-hour components, with the fixture's month-first and 12-hour presentation. Color well and editable combo box use custom popups. This is a fixed presentation without a general locale or time-zone service. |
| [views.hpp](../include/macui/views.hpp) | A command with an empty label is a separator. Action 0 means no choice. Bind accelerators separately from shortcut labels. Dialog responses are −1 for cancel, 0 while unresolved and 1 for confirmation. The popup supplies in-window interaction. Host-level modality and document ownership remain external. |
| [views.hpp](../include/macui/views.hpp) | Pass persistent `ScrollState` and current row to `table`. Rows are a flat vector in preorder with nesting determined by `level`. Use reordering on flat lists only, since it moves one element at a time. The scroll callback receives vertical displacement to subtract from content positions. Scrolling clips and damps velocity, then clamps at the ends. Elastic overscroll is unverified. |
| [ScrollHeader](scroll-edge.md) | Pass a header as the last argument of `scroll`. Include its height in the document and reserve it above the first row. The callback receives the positioned toolbar after the body and any Vulkan edge pass. Modes are `ScrollWithContent`, `Opaque` and `Blur`. |
| [window.hpp](../include/macui/window.hpp) | `navigation` draws a paired Back/Forward capsule and returns a NavigationAction. Enable each direction from the caller’s history. The regular bounds are 73 × 36 pt. It uses glass with a callback and a solid fallback without one or with reduced transparency. `window` updates a caller-owned in-canvas window and returns toolbar and content bounds. `menuBar` accepts flat command groups. `fileChooser` uses a caller-supplied tree of unique keys and requires at least 460 × 220 points. Its callback receives Open with a key or Cancel with an empty key. The host handles any file access. |

### Geometry, text and input

[Bezel generation](../include/macui/geometry.hpp) tessellates a fitted superellipse for the regular button and related controls. Other primitives include circles, polylines and ordinary rounded rectangles. A shared corner formula has not been established for all controls. [The measurement ledger](evidence.md) distinguishes fits from direct observations.

After creating the ImGui context and before the first frame, register the [platform default](../src/typography/defaults.cpp) once on an empty atlas. This selects the [system font adapter](../src/platform/system_macos.cpp) on macOS with Core Text enabled and the two embedded Inter faces elsewhere. To force Inter, substitute `MacUI::addEmbeddedFonts`.

```cpp
MacUI::addDefaultFonts(ImGui::GetIO().Fonts);
```

The macOS adapter requires an empty atlas and an ImGui backend that supports dynamic textures. Keep its sources together until teardown. Index 0 is the regular face and index 1 is the emphasized face. Use `ImGui::PushFont(io.Fonts->Fonts[1], size)` and `ImGui::PopFont()` around `Context::text` for emphasis. The remaining sources cache alternate glyph masks. Only requested glyphs are rasterized. For each baked point size Core Text resolves the system face, its metrics and individual advances. The field caret and text width queries share these advances. The canvas still uses the control's baseline and clip.

The [phase probe](../reference/measurements/font/phase.swift) sweeps one physical pixel at 1/64 px increments. The [observations](../reference/measurements/font/phase.txt) determine how many distinct horizontal placements to cache. Core Graphics draws each glyph within its measured interval in a temporary RGB buffer. The loader keeps separate alpha masks for dark and light ink because smoothing depends on polarity. Foreground brightness selects the mask, with disabled text following the appearance of its backing. That choice is provisional on colored or translucent backgrounds. Vulkan tints each mask and draws it at a physical pixel boundary. Fractional advances accumulate before quantization. The backend retains its ordinary sampler for graphics and uploads the atlas using its usual texture updates. The library never writes system glyphs to disk as a font asset.

This is a code-point renderer. Core Text line shaping, fallback runs, emoji and complex scripts remain open. Measurements cover integer sizes 8–64 pt. Smaller sizes use the 8 pt phase count. A 2× bitmap probe and [density test](../tests/unit/system_fonts.cpp) exercise the math. Actual Retina screenshots are still required.

The embedded Inter faces use FreeType light hinting with linear advances. `Context::text` places each antialiased mask on the physical pixel grid at the current density. It advances the pen by fractional widths, which keeps the field caret and label layout on the same metrics. Custom font sources retain their own rendering settings.

For a portable font file, call `MacUI::useOpticalSizes(ImGui::GetIO().Fonts)` before adding font sources. The [FreeType adapter](../src/typography/optical.cpp) initializes the backend face, reads the variation axes, sets `opsz` to the configured source size clamped to its range and preserves other axis defaults. This sets a source-wide optical size. Requesting multiple draw sizes from that source does not select a separate optical size per draw.

For the local SFNS face (PostScript name `.SFNS-Regular` or prefix `SFNS_`), the adapter also corrects glyph advances in the measured 9–17 range using the mean residual for the probe string. At size 13, the [Core Text measurement](../reference/measurements/font/coretext.txt) was 54.4946 points and the [optically adjusted FreeType measurement](../reference/measurements/font/freetype.txt) was 55.0938. The difference over eight letters is about −0.0749 points per glyph. This is a tracking estimate. Pair kerning, script shaping, ligatures and raster coverage can still differ. Other faces need independent validation. Only the FreeType path uses synthetic emboldening. Configure macOS with `-DMACUI_CORETEXT=OFF` to omit the system adapter entirely.

The context computes an aligned baseline and positions the current baked font using its ascent. It clips text to the declared rectangle. Hosts should provide truncation policy for constrained labels. The field implementation uses committed ImGui input characters and supplies the IME insertion location to the platform backend. The editor does not implement full grapheme segmentation, bidirectional layout or a preedit renderer.

### Clock and persistence

[Spring](../include/macui/animation.hpp) integrates position and velocity analytically for a piecewise constant target, with underdamped, critical and overdamped branches. Supply angular frequency in radians per second and a dimensionless damping ratio. Retarget without recreating the spring to preserve velocity. `Context::animate` keeps a spring per ID. Call it once per property per frame. First use starts at the target. A skipped frame or Reduce Motion snaps the property to its target and clears velocity. The context periodically retires old entries.

For controlled replay use a monotonic sequence such as `frameIndex / 60.0`. Input repeat and navigation also use ImGui's clock, so deterministic interaction tests should control `io.DeltaTime`. The fitted switch coefficients and the observed trajectory differ. See [motion measurements](metrics.md) for error definitions and capture limits.

## Vulkan material integration

```cpp
#include <macui/ui.hpp>

void glassFrame(MacUI::Context& ui, double now, ImDrawCallback renderGlass) {
    ui.begin(now, renderGlass);
    ui.checker({0, 0, 320, 160}, 16);
    ui.glass({60, 44, 200, 72, 24});
    ui.text({60, 44, 200, 72}, "Details", 13, 0, true);
    ui.end();
}
```

The callback runs during Vulkan draw submission. It must enter and leave with the renderer's color pass active. [submitGlass](../apps/showcase/passes.hpp) is the host implementation. Provide the same callback for menus, notices, dialogs, navigation and tracking controls. Without it, controls draw solid fallback surfaces and omit backdrop effects. See [glass controls](glass-controls/README.md) for profile details.

1. Create one `GlassRenderer` per compatible render configuration. Supply the physical device, device, a single-color LOAD/STORE render pass and an RGBA8 or BGRA8 UNORM format. The pass must start and finish in `COLOR_ATTACHMENT_OPTIMAL`. The target contains opaque sRGB bytes and has color-attachment and transfer-source usage.
2. Record the background first. `Context::glass` scales geometry and the optical scale by the uniform ImGui framebuffer scale, copies the clip from the current draw list, sets the theme flags and schedules two callbacks. If calling `GlassRenderer::draw` directly, supply **physical pixel** bounds and clip yourself. Direct optical lengths use the supplied scale. A zero clip extent denotes the whole target.
3. At the first callback, copy `sizeof(MacUI::Glass)` bytes from `cmd->UserCallbackData`. End the active render pass. Invoke `draw(commandBuffer, image, extent, params, frameIndex, passIndex, framebuffer)` on the same graphics queue. The renderer records image barriers, refreshes a backdrop region with sampling margins, builds the needed mip levels and draws inside its own pass. Its output is ready for another color attachment pass.
4. Resume the compatible LOAD pass with the same framebuffer. The second callback asks the ImGui backend to restore its graphics state. Later foreground controls appear over the glass. Subsequent glass calls see all earlier layers. A smooth union uses the optional second shape within one call. A nested UI region needs explicit clipping.
5. Keep the frame index in 0–7 and the extent fixed for each submitted frame. Reuse a slot only after its fence signals. Increment the pass index for ordered draws. Destroy the renderer after its work completes and before releasing its device and pass.

See [glass.md](glass.md) for optical parameters, debug modes, fit data and color processing. The 8-bit UNORM scene stores encoded color. The glass path filters the encoded UNORM snapshot and blends tint and coverage in linear light. The pigment transfer includes display-domain fits. The normal ImGui path blends directly into UNORM, so the complete frame is not a floating-point linear-light compositor.

### Resources, timing and portability

The [showcase host](../apps/showcase/main.cpp) requests Vulkan 1.1 for both the instance and ImGui backend. It requires BGRA8 or RGBA8 UNORM with `VK_COLOR_SPACE_SRGB_NONLINEAR_KHR`, SDL3 surface extensions, `VK_KHR_swapchain`, one graphics queue with presentation support and a swapchain with transfer-destination usage. It enables portability enumeration and the device portability subset where advertised. Only the acquired image receives the copy and transition to presentation. Even hidden capture runs still create an SDL window and swapchain. A display-free server needs its own offscreen host.

The [scene](../apps/showcase/scene.hpp) and backdrop are device-local, allocated lazily per fence slot. A full-size four-byte scene and a four-byte backdrop with up to six mip levels consume about 9.33 bytes per framebuffer pixel per used slot before allocation alignment, swapchain and driver overhead. The renderer requires filtered sampling and blit source and destination support on the matching UNORM format, one combined sampler and 128 bytes of fragment push constants. Unsupported glass formats or features raise errors. HDR, wide gamut and MSAA resolve are outside this pass.

The showcase reuses pipelines and descriptors. The ImGui backend receives a process-local Vulkan pipeline cache. The glass pipeline is created once without a separate cache. No persistent disk cache is supplied. Every material invocation splits a batch and refreshes its background. The number, bounds and overlap of surfaces matter to GPU cost. The host can wait for device idle during resize and teardown. Normal frames wait for the relevant fence. Final PNG export alone requests a host-visible coherent transfer buffer.

Timestamp queries are enabled if the queue family exposes valid timestamp bits. The host reads prior results on slot reuse, masks counter wrap and applies the device's timestamp period. The measured interval includes scene rendering and the swapchain copy, excluding PNG transfer and presentation. CPU frame rate is a separate statistic. [Visual results](visual-fidelity.md) are specific to their recorded environment. Windows and Linux use native Vulkan when available. The measured Mac configuration uses MoltenVK. Separate display, driver, font and accessibility testing remains necessary for each platform.

## Dear ImGui upgrade checklist

The library uses Dear ImGui for registration, input and draw submission without changing upstream files. Keep the pinned revision until the following dependencies are checked.

- The Core Text path uses the pinned internal ImFontLoader callbacks, atlas rectangle packing, UTF-8 decoding, baked font density and RenderChar clipping. Check mask alignment and source destruction when upgrading.
- The FreeType adapter compiles the upstream FreeType implementation once inside its own translation unit to access private source data and callbacks. Compiling another copy would duplicate definitions.
- Fields, pickers and selection controls use `imgui_internal.h` for text conversion, focus state, IME data and cancellation of navigation when a control consumes an arrow key. The fixture runner uses internal activation for focus tests.
- [swapchain.hpp](../apps/showcase/swapchain.hpp) declares two backend functions absent from the public header. It calls creation and command buffer setup separately to avoid the combined helper's pre-acquisition image transitions. The showcase procedural background uses the draw list's current vertex index.
- Recheck the reset-render-state callback, pool sizes, draw callback payloads and dynamic font atlas behavior. Run CTest, the Vulkan validation layer and full-frame visual comparison after upgrading.

## Sizing and capture isolation

Pass an optional fourth argument such as `MacUI::ControlSize::Mini` to `Context::toggle` with the 54 × 24 layout rectangle. The visual track is centered on it and may extend beyond the rectangle for larger sizes. Allow room in the row and clip region. The default size is regular. [Measurements](../reference/measurements/switch-layout.txt) cover five active pink samples.

The host accepts `--batch jobs.tsv` for controlled samples. Each row contains a sample stem, positive frame count and destination PNG path separated by tabs. Prepare writable parent directories first. Each job gets a fresh Dear ImGui context and backend, input state, font atlas and MacUI state. The scene allocations, Vulkan device and swapchain persist. The host waits for completion, reads the last frame, shuts down the backend and resets its dedicated descriptor pool between jobs. The material renderer owns a separate pool. This mode trades some throughput for deterministic focus and input.

[Photo submission](../apps/showcase/photo.cpp) uses the pinned backend's experimental RegisterUserTexture and UnregisterUserTexture functions for the independent CC0 backdrop. Backend shutdown retires the GPU image before CPU pixels are released. This is an additional Dear ImGui upgrade checkpoint.

[Sidebar layout and compositing](sidebar.md) cover the two-phase API. Content is drawn before the sidebar callback. The sidebar snapshot covers the pane and an adjacent light sampling strip. Its existing push block carries the leading artwork coordinate and material flags. Sidebars use this coordinate to gate ambient sampling and leave the transmitted image in place. Other glass can still opt into mirroring.

## Pressed controls

[Slider and switch tracking](thumbs.md) uses a separate spring for thumb lift. The single-capsule shader reuses the secondary rectangle’s x slot for the track center, with the profile in the material flags. The main geometry and clip are still in physical pixels after Context submission.

## Popup placement

Use `ui.popover(trigger, {160, 64}, "Details")` to attach a popover to the current control rectangle. Its arrow points to the trigger and switches to the bottom edge when the body opens above. The original two-argument call still takes a preferred body rectangle and uses the implied tip as its anchor. The caller owns visibility.

The [placement helpers](../src/components/popup.hpp) use the main viewport work area in logical points each frame. They reserve up to 12 pt for the selection menu shadow. Pull-downs, menu bars, tooltips and pickers prefer space below the trigger. Context menus keep their click location. Nested menus try the other side when there is more space there. Selection menus preserve the checked row's alignment where possible. The final pass fits the body in the work area. If there is insufficient room on either side, an overlay can overlap its anchor or parent. Very narrow hosts can clip long labels within a bounded row.

Oversized lists use Dear ImGui window scrolling with a custom indicator. Row coordinates, the hit clip and drawing all use the same panel and scroll offset. The host uses one ImGui viewport. A separate multi-window desktop placement policy has not been tested.

[Bottom menu](menu-bottom.png) · [Left-opening submenu](menu-nested.png) · [Anchored popover](popover-site.png)

Reproduce the first two captures with the hidden showcase. Each `--click` resolves an enabled element by semantic name and queues a pointer move, press and release over five frames.

```sh
./build/showcase --click Composite --frames 12 --output build/menu-bottom.png
./build/showcase --page 4 --click Actions --click Export --frames 16 --output build/menu-nested.png
ctest --test-dir build -R popup --output-on-failure
```

## Video overlays

[Player and videoControls](player.md) separate transport state and presentation from decoding. Submit the current movie frame first, then the in-video glass and its foreground. Material flag 32 selects the media transfer and uses the tint alpha for visibility. Flag 16 selects circular capsule ends. With media enabled, flag 128 selects the fitted TV utility panel cap and neutral lift. Flag 256 selects the darker circular transport glass. Together, 384 selects the dark track menu. The profiles are mutually exclusive and share the backdrop, refraction, reflection and shadow path. Slider tracking uses the existing independent thumb pass. No additional descriptors or push constants are required for this material. The showcase's optional movie texture uses a separate ImGui descriptor and per-acquired-image staging allocations.

A [track provider](player.md#track-provider) belongs to the media source. The display thread requests a value snapshot for an open menu. Each row uses its stable ID for input and selection. The selection callback decides whether to dismiss the popup. The next snapshot supplies the checked state. Caption queries use the same source and player clock. The field adapter preserves existing hosts. The [showcase adapters](../apps/showcase/track_providers.hpp) isolate FFmpeg, demo captions and regression data from the SDK.
