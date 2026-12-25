# Glass controls on macOS 26.5.2

The same Vulkan material pass now serves tracking thumbs, glass plates, popups, picker panels, sidebars, notices, dialogs and media controls. The renderer samples the live color attachment in draw order. Different optical profiles preserve the rail projection, panel legibility and video transmission measured for each family. Rebuild hosts that copy the public `Glass` struct. The push constants still occupy 128 bytes.

## Green switch at 4×

| Before | After |
|---|---|
| ![Earlier desktop switch](before.png) | ![Desktop switch with projected shading](on.png) |
| [Off while held](off.png) | [Released](released.png) |

The supplied 380 × 478 iOS JPEG is a visual guide. Its scale, build and color profile are unknown. The images above are Vulkan renders of the regular desktop switch at a simulated 4× framebuffer scale with a custom green accent and a #1c1c1e background. The desktop rail measures 54 × 24 points, with a raised 50 × 30 thumb. We preserved its geometry. No iOS image was used as a texture or included in the macOS scores.

The upper band follows the distance to the projected rail. At x = 191, green levels at rows 48, 54 and 80 changed from 209, 212, 212 to 186, 197, 217. The unlit right wall stays dark. The shader distinguishes ambient accent from light coming through the actual rail and shares the slider's finite rail geometry, split-channel sampling and exterior falloff. The transition between a dark-card shadow and the brighter borderless native shadow uses the backing luminance just above the switch. This is an inference from two environments. Complex backdrops and different iOS variants need additional observations.

## Larger surfaces

- [Menus](menu.png), combo and color panels use a common popup material. Popovers evaluate the arrow and body as one silhouette so there is no internal border. The popover shadow stays off, matching the neutral 25F84 captures.
- Navigation and the collapsed sidebar plate react to press. Sidebar mirroring, inactive transfer and overlapping layers retain their original sampling rules.
- General glass uses a second reflection path, a directional rim, slight channel separation at large bends, and a local color contribution to the shadow. The strong color channel rolls off on highly saturated dark rims. [Red](red.png) and [blue](blue.png) illustrate the calibration probes.
- [Cinema](cinema.png) uses the surrounding video and a visibility-dependent shadow. Inline has a press-dependent shadow. Video transmission and the measured veil remain separate from the milky panel transfer.
- Reduce Transparency suppresses live transmission. Without a host glass callback the controls fall back to solid fills. Standard opaque buttons, text fields and other non-glass controls keep their original appearance.

## Verification

[Full comparison data](comparison.json) includes the same 56 static and 12 tracking frames before and after the change. Full-frame measurements use original 1× macOS 26.5.2 build 25F84 captures. No scaling or masking was used.

| Family | Cases | Mean SSIM before | After | Mean RGB error before | After |
|---|---:|---:|---:|---:|---:|
| Switch held and dragged | 6 | 0.989000 | 0.995398 | 0.4558 | 0.2148 |
| Glass | 52 | 0.993138 | 0.993454 | 0.8202 | 0.8008 |
| Popover | 2 | 0.996072 | 0.996427 | 0.1276 | 0.1290 |
| SwiftUI glass | 2 | 0.996973 | 0.996973 | 0.3739 | 0.3739 |

The six paired slider frames remained byte-identical to the preceding Vulkan captures. Glass passed 28 of 52 static comparisons, up from 26, with the two improvements on dark saturated planes. The two popovers improved in SSIM with a small increase in aggregate color error. Text backdrops remain difficult. All six switch states still exceed the 1 px maximum edge deviation gate, ranging from 1.41 to 8.06 px. The light held case worsened on this metric. The three Inline WebKit replays retained their existing scores and metadata blockers. Cinema and opened menus still need matched native captures.

| State | AppKit | Vulkan | Error |
|---|---|---|---|
| Dark held | [Native](../../reference/measurements/held/toggle-dark/0014.png) | [Render](toggle-dark-held.png) | [Heatmap](toggle-dark-held-heat.png) |
| Dark dragged | [Native](../../reference/measurements/held/toggle-dark/0042.png) | [Render](toggle-dark-drag.png) | [Heatmap](toggle-dark-drag-heat.png) |
| Light held | [Native](../../reference/measurements/held/toggle-light/0014.png) | [Render](toggle-light-held.png) | [Heatmap](toggle-light-held-heat.png) |
| Light dragged | [Native](../../reference/measurements/held/toggle-light/0042.png) | [Render](toggle-light-drag.png) | [Heatmap](toggle-light-drag-heat.png) |

## Reproduce

Use the project's Python environment and Vulkan build. The green-switch check uses actual ImGui press and drag input, checks that the preview commits on release and samples the raised thumb and shadow.

```sh
cmake --build build
ctest --test-dir build --output-on-failure
.venv/bin/python tests/visual/glass_controls.py build/showcase build/green-check
.venv/bin/python tests/visual/thumb.py --output build/tracking-check
.venv/bin/python tools/capture/regress.py --output build/static-check
.venv/bin/python tests/visual/player.py build/showcase build/player-check
```
