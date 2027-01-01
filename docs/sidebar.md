# Collapsible glass sidebar

Use the sidebar button opposite the window controls or press **Control–Command–S** on macOS and **Ctrl–Alt–S** on Windows or Linux. When the sidebar is hidden the button stays beside the page title. Drag the trailing edge to resize. The selected page, filter, scroll position and preferred width persist when the pane closes. Reduce Motion snaps to the endpoint. Reduce Transparency suppresses content extension. The showcase uses a 200–300 pt range with 730 pt reserved for the detail page.

[Expanded](showcase.png) · [Mid-collapse](sidebar-mid.png) · [Collapsed](sidebar-closed.png) · [Dark](sidebar-dark.png)

The search field starts 46 pt from the top of the window. The 14 pt traffic lights have 12 pt of space above and below them inside the pane. The [macOS host](../apps/showcase/window_macos.mm) applies a continuous 26 pt mask, a subtle rim and a native shadow in both restored and maximized windows. Only fullscreen removes the mask radius and rim. The screenshots here show the rectangular Vulkan framebuffer before macOS composites the window.

## Scrolling under the window controls

![Rows passing behind the pinned search field and footer](sidebar-scroll.png)

Run `./build-desktop/showcase --page Controls --appearance dark --sidebar-scroll 14` at the initial window size. The list scrolls behind the pinned search field. The lights, toggle, search text and MacUI build information stay sharp. Each end softens only while more content exists beyond it. Reduce Transparency and Increase Contrast clip the rows instead. At full height the entire list may fit.

To reuse this layout, pass a `ScrollHeader` and `ScrollFooter` to `scroll` inside the sidebar callback. Include both heights in the document. The final header flag selects sidebar sampling. Keep the outer 4 pt of each side free of row ink so the shader can estimate the live background. The foreground callbacks run after filtering. Input is clipped to the exposed middle of the list.

```cpp
// 'state' is a persistent MacUI::ScrollState. 'pane' comes from Sidebar::draw.
auto view = pane.inset(6);
// Include <macui/field.hpp> and keep a persistent std::string query.
MacUI::ScrollHeader header{68, MacUI::HeaderMode::Blur, 0, [&](MacUI::Rect bar) {
    auto search = bar.relative({4, 32, bar.w - 8, 28});
    if (MacUI::field(ui, "filter", search, query, MacUI::Field::SearchOnGlass, "Search"))
        state = {};
}, true};
MacUI::ScrollFooter footer{48, [&](MacUI::Rect bar) {
    ui.text(bar.inset(8), "My library", 13);
}};
std::vector<std::string> matches;
for (int i = 1; i <= 40; ++i) {
    auto title = "Playlist " + std::to_string(i);
    if (title.find(query) != std::string::npos)
        matches.push_back(title);
}
const float height = header.height + 32 * matches.size() + footer.height;
MacUI::scroll(ui, "library", view, height, state, [&](float offset) {
    float y = header.height - offset;
    for (const auto& title : matches) {
        ui.text(view.relative({8, y, view.w - 16, 32}), title, 13);
        y += 32;
    }
}, header, footer);
```

Set `sidebar.toggleOrigin = {102, 13}` before layout to make room for the lights when collapsed. With this placement the expanded toggle has 5 pt of clearance above and to the right. After drawing the sidebar, call `MacUI::trafficLights(ui, "host", {27, 27}, maximized, interactive)` from `<macui/window.hpp>`. Dispatch its `WindowAction` in the host. Passing `false` for `interactive` draws the lights without registering input. See the [dashboard](../apps/showcase/dashboard.cpp) and [SDL window integration](../apps/showcase/main.cpp).

## Integration

Keep one [Sidebar](../include/macui/sidebar.hpp) per split view. Call `layout` first, draw the detail view, then call `draw` with the same ID and a navigation callback. Use the context's Vulkan glass callback as described in [architecture](architecture.md). Coordinates are points.

```cpp
#include <macui/sidebar.hpp>
struct Navigation {
    MacUI::Sidebar sidebar;
    int page = 0;
    void draw(MacUI::Context& ui, MacUI::Rect bounds) {
        auto split = sidebar.layout(ui, "main-nav", bounds);
        auto area = split.detail;
        ui.fill(area, MacUI::rgb(ui.theme.dark ? 0x1e1e1e : 0xffffff));
        ui.text({area.x+70,area.y+24,200,28}, page ? "Shared" : "Library");
        sidebar.draw(ui, "main-nav", split, [&] (MacUI::Rect p) {
            const char* labels[] = {"Library", "Shared"};
            for (int i=0; i<2; ++i) {
                MacUI::Rect row{p.x+10,p.y+44+24*i,p.w-20,24};
                if (MacUI::sidebarItem(ui,labels[i],row,labels[i],page==i))
                    page=i;
            }
        });
    }
};
```

The detail rectangle reflows as the pane slides off the leading edge. The navigation callback receives a translated, clipped pane with the original width. A closed pane registers no navigation rows. Reserve the button rectangle in your header. Use a unique ID for each item. Set `expanded` before layout for application-driven changes. Bind `shortcut` on the primary pane only. Set `extendBackground=false` to suppress the broad color spill. The pane can still transmit real content beneath it. The comparison page leaves its reference images isolated.

## Material and motion

Open **Laboratory → Sidebar Glass** for a [draggable gallery](sidebar-lab.png). Drag or scroll anywhere in the artwork area, including when a single swatch is completely hidden. Use the slider or presets to compare 96 pt away, 28 pt away, contact, half covered and [fully under](sidebar-under.png). Position measures the leading edge of the first print or swatch relative to the sidebar. Play moves the scene at 84 pt/s until paused. This is a test speed. The slide animation of the sidebar itself is independent.

The Vulkan material samples the actual framebuffer under the pane for refraction and local transmission. A second, vertically dispersed signal gathers color in a narrow strip at the divider and fades with distance into the pane. This replaces the mirrored detail image. The light and dark [fits](../tools/parameter-fitting/sidebar_spill.py) use seven isolated colors from an active AppKit overlay on 25F84. The sampling kernel, rim and blending model are independent approximations. The shader reuses the existing snapshot and mip chain.

The [before](../tests/visual/sidebar/before/metrics.json) and [current](../tests/visual/sidebar/current/metrics.json) comparisons cover a 218 × 560 region from (8, 196) to (226, 756) at 1×. This is the entire sidebar width below the last native row, including both side rims and bottom corners. The native and showcase toolbar and list differ. The scores describe the unobstructed material only. The comparison images show AppKit, Vulkan and absolute difference from left to right.

| Appearance and position | Previous SSIM | Current SSIM | Mean absolute error (0–255) |
|---|---:|---:|---:|
| [Dark, 28 pt away](../tests/visual/sidebar/current/dark-gap28-pair.png) | 0.96002 | 0.99789 | 0.378 |
| [Light, 28 pt away](../tests/visual/sidebar/current/light-gap28-pair.png) | 0.98036 | 0.99815 | 0.423 |
| [Dark, 176 pt under](../tests/visual/sidebar/current/dark-gap-176-pair.png) | 0.77131 | 0.97809 | 1.849 |
| [Light, 176 pt under](../tests/visual/sidebar/current/light-gap-176-pair.png) | 0.92362 | 0.98734 | 2.141 |

All 12 neutral and nonoverlap samples meet the static SSIM, median ΔE and edge thresholds in this calibration. The six overlap cases still miss at least one gate. The largest discrepancies occur around transmitted boundaries and rim color. The comparisons measure a calibrated set of synthetic scenes. Validation on unseen content, at 2× and in inactive windows remains pending.

The [native probe](../reference/measurements/sidebar/README.md) recorded both appearances at 1× on 25F84. The pane spans [8, 8, 218, 748] in a 1140 × 764 window with a 226 pt split. The selection is 24 pt high and inset 10 pt. The [corner analysis](../reference/measurements/sidebar/analysis.json) informs the sidebar shader and selected row. The showcase retains its own branding, search, icons, section spacing and footer. Its toggle sits on the trailing side of this custom header and moves to the upper left on collapse. The native probe has window buttons in the toolbar.

The [joint fit](../tests/visual/results/sidebar-fit.json) uses the observed right edge and a symmetric cubic Bézier time coordinate. The 248.7 ms duration and 25.5 ms opening offset include capture and scheduling effects. On interruption the component carries its current position and velocity into the next segment. Interruption behavior is provisional. [C++ layout replay](../tests/animation/sidebar.json) compares native timestamps with 30, 60, 120 and variable-rate positions. At 60 Hz the largest error was 3.91 physical pixels across both appearances. All 16 comparisons miss the one-pixel gate. These are position measurements. The different contents of the showcase and the probe preclude a like-for-like full-window pixel score.

## Reproduction

```sh
ctest --test-dir build -R sidebar --output-on-failure
./build/showcase --page "Sidebar Glass"
./build/showcase --sidebar-gap -72 --appearance dark --output build/halfway.png
.venv/bin/python tools/parameter-fitting/sidebar_spill.py
.venv/bin/python tests/visual/sidebar_spill.py build/showcase build/spill-replay
.venv/bin/python tools/parameter-fitting/sidebar.py
.venv/bin/python tests/animation/sidebar.py
./build/showcase --frames 100 --appearance dark --output build/sidebar-dark.png
./build/showcase --frames 9 --sidebar collapse --output build/sidebar-mid.png
./build/showcase --frames 100 --sidebar collapse --output build/sidebar-closed.png
```

The dashboard accepts `--sidebar open`, `closed`, `expand` and `collapse`. The last two start a transition on frame two. With a frame limit the host uses a 60 Hz simulation clock. Add `--gate` to the replay command for a failing exit status on measured differences.

## Flush trailing inspector

Use the same sidebar for a full-height overlay like the Icons inspector. Keep the instance between frames. Set `expanded` from a host button or a selection. The pane slides across the detail without shifting its layout.

```cpp
inspector.trailingOverlay = true;
inspector.width = 292;
auto layout = inspector.layout(ui, "details", host);
drawDocument(ui, layout.detail);
inspector.draw(ui, "details", layout, [&](MacUI::Rect pane) {
  if (ui.button("close", {pane.max().x - 80, pane.y + 20, 60, 28}, "Done"))
    inspector.expanded = false;
});
```

### Glass and input

MacUI resolves pointer input against the previous displayed frame's clipped glass silhouettes. Draw content first, then submit its overlay, then place controls on that overlay. Stable IDs keep controls in the right layer. A covered MacUI target in the same window and context cannot begin a click through the glass. Empty corners, shadows and the soft tail beyond a fixed scroll header remain interactive. Active drags retain their capture. ImGui handles separate popup windows.

For custom pointer handling, call `ui.pointerAvailable("region")` every frame at the region's layer and gate raw mouse events on its result. If registering a hit before drawing its own glass, call `ui.onGlass(hit.id)` immediately after the surface. An opaque replacement drawn outside `ui.glass` can register its footprint with `ui.glassBarrier(shape)`. Host event handlers and ordinary ImGui widgets that bypass MacUI need their own routing.
