# Dialogs

Use **Dialogs** in the showcase. Try **Confirmation** for the supplied Bluetooth example. Its buttons only change the preview status. **Alert**, **Sheet**, **Panel** and **Information** use the selected accent for their primary action. The swatches share state with Appearance. Cancel stays neutral. **Open dialog** presents the same design over the whole viewport.

![Confirmation over the moving landscape](dialogs.png)

[Light appearance with a purple action](dialogs-accent.png) · [Previous and current popup](../tests/visual/dialog/before-after.png)

## SDK

Include `<macui/views.hpp>`. Keep the open flag in the host and submit the dialog every frame, after the content it covers. A positive response accepts, a negative response cancels and zero indicates no decision. Both outcomes clear the flag.

```cpp
static bool show = false;
if (ui.button("discard", "Discard draft…"))
    show = true;

int answer = MacUI::dialog(ui, "discard-confirm", show, MacUI::Presentation::Confirmation,
                           "Discard this draft?", "You can’t undo this change.",
                           "Discard", MacUI::DialogAction::Destructive);
if (answer > 0) {
    // Discard the draft in the host.
}
```

Omit the final argument to use `ui.theme.accent`. Set the color before drawing the dialog. Return triggers the default action. Destructive actions have no global Return shortcut. Escape cancels. Information uses a full-width action. Long content scrolls above the buttons. The two action rows stack if the text does not fit horizontally.

Use `dialogPreview(ui, id, hostRect, presentation, title, body, label, role)` for an embedded interactive preview without a modal popup. The caller handles the return value and visibility. The showcase uses this path to let you change the appearance and backdrop while the example is visible.

## Measurements

Both the user crop and the native probe show two title lines and three body lines. The title starts at (22, 20) in a 216 pt column. The first title baseline is 33 pt from the top and the first message baseline is 75 pt. The last message baseline is at 107 pt. The button row starts at 126 pt. The SDK computes the height from the wrapped lines. It uses the registered emphasized and regular faces at 13 pt. The optional Core Text adapter supplies pair positioning for simple runs. Portable builds use the configured fonts, normally Inter.

The host receives a light or dark veil. A dedicated material in the shared shader samples the resulting scene, bends rays toward the center near the rim, and combines a local blur with a wider color sample. Fitted RGB coefficients operate in display code values. The rim, exterior keyline and offset shadow use the same continuous shape. Reduce Transparency uses an opaque body. Without a glass callback the SDK paints an opaque vector fallback.

### Supplied image and Vulkan

The left image comes from the supplied screenshot. The right image uses the dark solid showcase background. Both are 260 × 170 px. The original app's backdrop and color profile are unknown, so this pair is descriptive only. The supplied action fills and rim are slightly darker than the controlled SwiftUI samples.

![Supplied Bluetooth crop on the left and Vulkan reconstruction on the right](../tests/visual/dialog/bluetooth.png)

### Controlled SwiftUI comparisons

Each linked image shows SwiftUI, Vulkan and absolute RGB differences amplified 8×, in that order. The [report](../tests/visual/dialog/metrics.json) includes separate metrics for the entire panel and a 40 px surround on every side. The table uses the panel. No resizing, alignment search or text masking is applied.

| Appearance and chart | SSIM | Median ΔE00 | Max detected edge distance (px) |
| --- | ---: | ---: | ---: |
| [Dark solid](../tests/visual/dialog/solid-dark.png) | 0.99676 | 0.886 | 1.41 |
| [Dark stripes](../tests/visual/dialog/pattern-dark.png) | 0.99297 | 1.091 | 12 |
| [Light solid](../tests/visual/dialog/solid-light.png) | 0.99638 | 0.000 | 3 |
| [Light stripes](../tests/visual/dialog/pattern-light.png) | 0.99271 | 0.882 | 7 |

These are calibration cases. All four exceed 0.99 SSIM. None meets every gate. The maximum edge metric includes differences in detected stripe transitions near the curved rim, glyph coverage and the outline. It measures distances between detected edges, including missing edges. The dark stripe median color error is also above 1. Sheets, panels, single-action layouts, animation, keyboard behavior and other scales have no matched fidelity claim.

### Reproduce

Build the desktop preset with Core Text on the 1× reference Mac. Run from the project root with the visual comparison Python dependencies installed.

```sh
mkdir -p build-dialog
swiftc -parse-as-library reference/measurements/dialog/Dialog.swift -o build-dialog/probe
build-dialog/probe build-dialog/alert
for look in dark light; do
  for scene in solid pattern ramp normal; do
    build-dialog/probe "build-dialog/$scene-$look" --confirm "--$scene" "--$look"
  done
done
python3 reference/measurements/dialog/fit.py
python3 tests/visual/dialog.py
```

The probe requires screen recording access. Keep its window unobscured on the main display. It captures the 480 × 360 pt content region after presentation, as well as window-only samples for inspection. The native scene PNGs under `reference/measurements/dialog` retain the R25f-30 display profile. The fitting and comparison tools read that archive, leaving fresh captures in `build-dialog` for review. The probe uses sRGB #1F2121, a neutral ramp or six 80 pt color bands. The normal variant uses the system accent. The renderer uses the 1140 × 764 showcase at frame 10. Run with `--require-tolerance` to fail when any image gate is missed.
