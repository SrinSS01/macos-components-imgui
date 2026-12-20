# Native fixture capture

The [Swift executable](../reference/native-macos-app/Reference.swift) creates an AppKit accessory application on macOS 26. It displays native controls in a temporary borderless window, captures them, writes evidence and exits. SwiftUI samples use NSHostingView. The C++ build does not link this app.

## Reproduce the probes

Run from the repository root in a logged-in Mac desktop session with Xcode and the macOS 26 SDK selected. The tested environment is macOS 26.5.2 build 25F84, x86_64, Swift 6.3.2, SDK 26.5, 1920 × 1080 at 60 Hz, backing scale 1. Use a fresh destination for each experiment.

```sh
out=$(mktemp -d "$PWD/build-captures.XXXXXX")
tools/capture/native --scale 1 --out "$out/primary"
app=build/reference/MacUIReference
"$app" --components button,prominent --appearance dark --accent blue --size small --state disabled --out "$out/disabled"
"$app" --components text,search,secure --state focused --out "$out/focused"
"$app" --components button,toggle --inactive --out "$out/inactive"
"$app" --components swiftButton,swiftToggle,swiftGlass --out "$out/swift"
"$app" --components glass --background '#808080' --out "$out/grey"
"$app" --optics --out "$out/optics"
"$app" --components toggle --state off --record --out "$out/toggle-motion"
"$app" --components spinner --record --out "$out/spinner-motion"
```

The [wrapper](../tools/capture/native) compiles all Swift sources into `build/reference/MacUIReference` with a deployment target of 26.0. The first command captures button, toggle, menu, glass and popover in that order. Subsequent invocations can reuse this executable. The optional [batch script](../tools/capture/matrix) compiles again and runs the selected matrix of 244 stills and two recordings. It requires a nonexistent output directory.

```sh
tools/capture/matrix "$out/full"
```

Capture temporarily takes focus. It checks the requested key-window state before and after each still. Switching apps during a batch can abort the capture. Keep the pointer away from the centered controls except during hover tests. For a hover test the window moves under the pointer and verifies the pointer lies inside the control. Leave the pointer still, well inside the desired display. The tool does not move the pointer, change system accessibility settings or write global accent preferences. Existing PNG and JSON files are protected against replacement. A failed run may leave partial data. Preserve it separately and retry in a new directory.

## Coverage

Use comma-separated keys without spaces. The exact initial values, labels, size overrides and state restrictions are in [Controls.swift](../reference/native-macos-app/Controls.swift) and [Reference.swift](../reference/native-macos-app/Reference.swift).

| Family | Keys |
|---|---|
| Buttons | button, prominent, destructive, borderless, toggleButton, circular, icon, help, disclosure |
| Selection | toggle, checkbox, mixed, radio, slider, segmented, stepper |
| Input | text, secure, search, combo, numeric, date, time, color, editor |
| Presentation | menu, pulldown, popover, glass |
| Information | label, progress, spinner, level, group, separator |
| SwiftUI | swiftButton, swiftToggle, swiftGlass |

`menu` captures the closed NSPopUpButton. `pulldown` captures its pull-down variant. `popover` captures an NSPopover containing SwiftUI text with animation disabled. The reported frame measures the content view. The arrow extends above that frame. The process-only filter includes both windows in this case. Other stills use one desktop-independent window via ScreenCaptureKit. An optional `--bitmap` fallback caches view drawing. It refuses glass, popovers and recordings. Treat bitmap output as a separate experiment because it can miss compositor effects.

| Parameter | Behavior and limits |
|---|---|
| `--appearance light` or `dark` | Choose the application appearance. Metadata records the requested appearance and the view's effective appearance when available. |
| `--size` | mini, small, regular, large, extraLarge. Applied to NSControl and progress indicators. Some controls retain the same frame across sizes. SwiftUI samples use their own defaults. |
| `--scale` | auto or an attached display's actual backing scale, for example 1 or 2. An unavailable scale fails. No resampling. |
| `--accent` | system, red, orange, yellow, green, blue, purple, pink, graphite. Uses a process-local volatile argument domain. Verify the resulting sRGB accent in the sidecar. |
| `--state` | normal, hovered, pressed, focused, selected, disabled, off, empty. Allowed pairs vary by component. Pressed uses NSButton.highlight. Focus uses first responder assignment. Selected uses field text selection or an expanded disclosure. These are state fixtures and do not exercise the whole gesture. |
| `--inactive` | A second transparent window becomes key. This tests an inactive fixture window within the same app. |
| `--contrast`, `--require-reduce-motion`, `--require-reduce-transparency` | Assert the current system settings. The app refuses capture if the requested setting is off. Check the recorded values even when omitting these flags. |
| `--background` | Quoted six-digit sRGB hex, checker, gradient, vertical, rg, stripes, photo or text. Default is light #eeeeee or dark #222222. AppKit glass defaults to checker. |
| `--optics` | Eleven AppKit glass backgrounds. Produces one subdirectory per background. Run again with dark appearance for the other set. |
| `--record` | Only the off-to-on toggle and continuous spinner use this mode. Requires one component and an empty directory. |

## Coordinates and timing

Each PNG has a matching JSON sidecar. The canvas is 320 × 160 logical points. A view is fitted and positioned with floored half-differences in AppKit coordinates, then given 400 ms to settle. The console prints AppKit's bottom-origin frame. JSON `frame` uses **top-left** x, y, width and height in points. `baseline` is the top-origin y coordinate obtained from firstBaselineOffsetFromTop when positive. It can be present on a control with no text. It does not independently establish visible ink position. Physical PNG dimensions are `width` and `height`. Captures request sRGB and hide the cursor. The original 1× results are in [screenshots](../reference/screenshots).

[Recording.swift](../reference/native-macos-app/Recording.swift) requests a 1/120-second minimum frame interval. It saves complete SCStream samples as sequential RGBA8 PNGs beginning at 0000.png. The unnumbered PNG is the initial still. In frames.json, subtract triggerTime from each presentation timestamp to obtain elapsed seconds. The toggle trigger precedes the programmatic animator state change. The spinner trigger is only a marker during ongoing activity. Capture cadence varies. Do not assume a constant frame interval or infer motion in missing frames. Use the [measurement protocol](metrics.md) for replay.

## Reproducibility limits

The archived runs all use backing scale 1. This host rejected 2× and the three accessibility requirements when they were unavailable. Other displays, settings and builds need fresh native runs. Early captures have fewer fields than the current writer. The five primary light captures were refreshed on the same build to record the accent, accessibility settings and locale. See [the evidence ledger](evidence.md) for hashes and differences. Cursors, selected-text timing, shadows, spinner phase, display transitions and popover compositing can vary across repetitions. Only compare equivalent conditions. The archive lacks menu expansion, window resize and sheet motion.

## Additional inactive optics

From the project root after compiling the executable, run the commands below with a fresh destination. The photo uses the unmodified [CC0 source](dependencies.md) with a 320 × 160 viewport centered at (300, 200). The optional `--overlap` argument requires `--components glass`. It places a second NSGlassEffectView at [150, 72, 136, 64] in top-left coordinates, with a corner radius of 22. Its bounds and the photo viewport are additional equality checks in the comparator.

```sh
"$app" --optics --inactive --out "$out/additional/inactive/optics"
"$app" --optics --inactive --appearance dark --out "$out/additional/inactive/dark/optics"
tools/capture/materials "$out/additional" --inactive
```
