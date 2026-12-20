# Collapsible glass sidebar

Use the sidebar button next to MacUI or press **Control–Command–S** on macOS and **Ctrl–Alt–S** on Windows or Linux. When the sidebar is hidden the button stays beside the page title. Drag the trailing edge to resize. The selected page, filter, scroll position and preferred width persist when the pane closes. Reduce Motion snaps to the endpoint. Reduce Transparency suppresses content extension. The showcase uses a 200–300 pt range with 730 pt reserved for the detail page.

[Expanded](showcase.png) · [Mid-collapse](sidebar-mid.png) · [Collapsed](sidebar-closed.png) · [Dark](sidebar-dark.png)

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

The detail rectangle reflows as the pane slides off the leading edge. The navigation callback receives a translated, clipped pane with the original width. A closed pane registers no navigation rows. Reserve the button rectangle in your header. Use a unique ID for each item. Set `expanded` before layout for application-driven changes. Bind `shortcut` on the primary pane only. Set `extendBackground=false` where content should not be mirrored. The comparison page leaves its reference images isolated.

## Material and motion

The showcase renders the detail view before the panel. The glass renderer extends the source region of its existing GPU snapshot to cover the reflected content. `mirrorX` is the leading edge of the detail artwork. The fragment shader reflects the displaced sample about that axis and filters it through the mip chain. The original destination remains available for the shadow and antialiased edge. The approach follows the visual description of mirroring and blurring in [Apple’s WWDC25 overview](https://developer.apple.com/videos/play/meet-with-apple/201/?time=1303). The showcase uses a 32-point scattering footprint and neutral saturation as provisional choices. There is no additional CPU readback on interactive frames.

The [native probe](../reference/measurements/sidebar/README.md) recorded both appearances at 1× on 25F84. The pane spans [8, 8, 218, 748] in a 1140 × 764 window with a 226 pt split. The selection is 24 pt high and inset 10 pt. The [corner analysis](../reference/measurements/sidebar/analysis.json) informs the sidebar shader and selected row. The showcase retains its own branding, search, icons, section spacing and footer. Its toggle sits on the trailing side of this custom header and moves to the upper left on collapse. The native probe has window buttons in the toolbar.

The [joint fit](../tests/visual/results/sidebar-fit.json) uses the observed right edge and a symmetric cubic Bézier time coordinate. The 248.7 ms duration and 25.5 ms opening offset include capture and scheduling effects. On interruption the component carries its current position and velocity into the next segment. Interruption behavior is provisional. [C++ layout replay](../tests/animation/sidebar.json) compares native timestamps with 30, 60, 120 and variable-rate positions. At 60 Hz the largest error was 3.91 physical pixels across both appearances. All 16 comparisons miss the one-pixel gate. These are position measurements. The different contents of the showcase and the probe preclude a like-for-like full-window pixel score.

## Reproduction

```sh
ctest --test-dir build -R sidebar --output-on-failure
.venv/bin/python tools/parameter-fitting/sidebar.py
.venv/bin/python tests/animation/sidebar.py
./build/showcase --frames 100 --appearance dark --output build/sidebar-dark.png
./build/showcase --frames 9 --sidebar collapse --output build/sidebar-mid.png
./build/showcase --frames 100 --sidebar collapse --output build/sidebar-closed.png
```

The dashboard accepts `--sidebar open`, `closed`, `expand` and `collapse`. The last two start a transition on frame two. With a frame limit the host uses a 60 Hz simulation clock. Add `--gate` to the replay command for a failing exit status on measured differences.
