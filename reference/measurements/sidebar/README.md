# Sidebar probe on macOS 26.5.2 (25F84)

[Sidebar.swift](Sidebar.swift) presents a 1140 × 764 point AppKit window with a full-size content view, unified icon-only toolbar, standard toggleSidebar item, tracking separator, NSSplitViewController, sidebar item and source-list table. The program requests divider position 226. A five-point green stripe painted 32 points inside the detail view provides a measurement target. It calls the public toggleSidebar action twice. ScreenCaptureKit is restricted to the process's own window, excludes cursor and exterior shadow, and requests sRGB. The tool does not change preferences or move the pointer.

## Reproduce

In a logged-in macOS session with Xcode and the macOS 26 SDK, run these commands from the project root. Each run creates a new directory. Use fresh destinations to preserve earlier measurements. The analysis currently expects 1× captures. It uses the project's [visual test packages](../../../tools/visual-diff/requirements.txt).

```sh
mkdir -p build
swiftc -parse-as-library -target "$(uname -m)-apple-macosx26.0" reference/measurements/sidebar/Sidebar.swift -o build/SidebarProbe
build/SidebarProbe build/check-light
build/SidebarProbe build/check-dark --dark
.venv/bin/python reference/measurements/sidebar/analyze.py "$PWD/build/check-light" "$PWD/build/check-dark" > build/check-sidebar.json
```

Run the last command without directory arguments to recompute the archived [analysis](analysis.json) from [active](active/measurements.json) and [dark](dark/measurements.json). Both captures had key status at the recorded endpoints. The earlier [first](first/measurements.json) and [light](light/measurements.json) trials predate the scanline recorder and icon-only setting. The first lacked a toolbar button and key status. The second used icon and label mode with a 66 pt content offset. Treat those two as historical experiments, separate from the primary pair.

## Evidence

The active 1× sidebar view spans [8, 8, 218, 748] in window-local top-left points. Its top safe inset is 44, putting the first 24-point row at y=52. In these samples the first selected background runs from x=18 to x=216 exclusive. The detail view spans [226, 0, 914, 764] when expanded and [0, 0, 1140, 764] when collapsed. The toggle's view changes from [97, 12, 34, 28] to [96, 8, 40, 36]. The left side of this toolbar also contains standard window controls. The minimum sidebar thickness is 140. The maximum reports the unspecified sentinel −1. Width 226 was chosen to match the prior showcase.

Each measurements.json contains trigger times from CMClockGetHostTimeClock, and pairs of complete sample presentation times relative to the trigger in seconds and the green marker's leading x pixel. Each .bgra file contains uncompressed rows at y=78 then y=440 in the corresponding order, each 1140 pixels of 4 BGRA bytes. The y=440 row independently reveals the outer right rim. [Analysis](analyze.py) finds the rightmost green-channel drop greater than six levels in the first 260 pixels. An absent edge corresponds to zero. The resulting [seconds, rim x, detail x] series agrees exactly between these two independent position observations. The frame interval varies. Neither the first observed movement nor the first observed completion establishes the exact trigger latency or animation duration. Missing samples remain missing.

The corner fits minimize residuals over the upper-right corner in a simple generalized rounded-rectangle model. The dark rim approximation assumes a one-point band, with a peak green value of 59 against a local baseline of 30. The light selection fit uses green levels 77 and 250. The fitted radii and exponents are model parameters for those samples. The probes establish neither AppKit's actual drawing algorithm nor pixel parity with the showcase. All native images are inspection evidence only.

## Measuring light beside and under a sidebar

Pass `--spill` to the same probe to enable the detail item's `automaticallyAdjustsSafeAreaInsets`. This puts a full-window detail view under the native sidebar. The capture checks the geometry and key window. Keep the probe frontmost. Use a fresh folder per run.

```sh
build/SidebarProbe build/spill-light --spill
build/SidebarProbe build/spill-dark --spill --dark
build/SidebarProbe build/iso-light --spill --isolated
build/SidebarProbe build/iso-dark --spill --isolated --dark
```

The [archive](spill) includes unmodified sRGB captures at 1× and JSON conditions. Coordinates start at the top left. The RGB series places 144 × 112 pt red, green and blue rectangles at y = 260, 424 and 588 with x = 226 + gap. A negative gap places part or all of the rectangle behind the panel. The isolated series uses only the middle rectangle at y = 424 and cycles through the listed sRGB colors. It separates lateral spill from local transmission. The file suffix `--176` encodes a negative gap. The display waits 400 ms per RGB frame or 630 ms for an isolated sample. There is no motion or timing inference in this experiment.
