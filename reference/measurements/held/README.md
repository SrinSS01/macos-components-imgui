# Held slider and switch on macOS 26.5.2 (25F84)

[Held.swift](Held.swift) records the regular AppKit NSSlider and NSSwitch in a 320 × 160 pt sRGB window at 1×. The window's background is #2c2c2e in dark appearance and #eeeeee in light appearance. The recorded system accent is pink (#f74f9e). Each of the eleven runs reports a key window at every event and at completion, with Increased Contrast, Reduce Motion and Reduce Transparency off. The native images are comparison inputs only.

| Control | Idle | Held | First drag | Second drag | Released |
|---|---|---|---|---|---|
| NSSlider dark | [0](slider-dark/0000.png) | [27](slider-dark/0027.png) | [28](slider-dark/0028.png) | [29](slider-dark/0029.png) | [57](slider-dark/0057.png) |
| NSSlider light | [0](slider-light/0000.png) | [27](slider-light/0027.png) | [28](slider-light/0028.png) | [29](slider-light/0029.png) | [57](slider-light/0057.png) |
| NSSwitch dark | [0](toggle-dark/0000.png) | [14](toggle-dark/0014.png) | [32](toggle-dark/0032.png) | [42](toggle-dark/0042.png) | [58](toggle-dark/0058.png) |
| NSSwitch light | [0](toggle-light/0000.png) | [14](toggle-light/0014.png) | [32](toggle-light/0032.png) | [42](toggle-light/0042.png) | [58](toggle-light/0058.png) |

## Acquisition

ScreenCaptureKit reads only the probe's own window, with cursor and exterior window shadow excluded. Each frames.json contains the presentation timestamps in seconds of the complete PNGs in numeric order, along with the trigger times, pointer coordinates and pre-event values. Event types 1, 6 and 2 mean down, drag and up. Timers run in common modes. No global input is posted.

The switch receives synthetic mouse events targeted to this process with CGEvent.postToPid. Synthetic events sent to the slider did not sustain tracking in an exploratory run. The probe therefore calls the NSSliderCell public startTracking, continueTracking and stopTracking methods directly with local points. The slider timing measures tracking calls through display capture. It excludes hardware and application input dispatch. The switch timing includes synthetic dispatch. Neither experiment establishes physical mouse latency.

## Observations

[Analysis](analysis.json) summarizes 595 complete frames. [analyze.py](analyze.py) scans inward for an eight-level change between adjacent green samples along the central axes. The boxes below include both detected edge pixels. The held switch has a higher contrast bottom rim in dark appearance. The one-row difference may reflect the measurement threshold. These are raster extents, not NSView frame sizes.

| Appearance | Held raster [x,y,w,h] | Green channel at original thumb center, idle → held | Down to settled sample | Up to settled sample |
|---|---|---|---|---|
| Slider dark | [148,70,25,20] | 223 → 82 | 167.44 ms | 181.97 ms |
| Slider light | [148,70,25,20] | 255 → 213 | 162.09 ms | 176.01 ms |
| Switch dark | [126,65,50,31] | 227 → 98 | 236.03 ms | 235.41 ms |
| Switch light | [126,65,50,30] | 255 → 194 | 238.44 ms | 223.06 ms |

The settled sample is the first whose green value remains at its final value through the rest of the phase. Down uses the pixel at y=80, x=160 for the slider and x=151 for the switch. Up uses x=193 and x=169 respectively. Capture cadence varies and unchanged frames may be absent. These single-pixel times do not measure full-frame convergence.

- The slider reveals the track through the enlarged thumb. Its visible unfilled side at x=220 stays unchanged. Its exposed pink fill at x=100 changes from RGB (248,84,160) to (249,101,169) in dark appearance and from (241,77,154) to (217,69,139) in light appearance. At the two drag locations the measured values are 0.6185185 and 0.7370370. These agree with a delta of 16/135 and 32/135 for a 160 pt track.
- The switch shows a smaller section of the track through the thumb. In dark appearance the central column's brighter track interior spans y=71…88 and the upper and lower rim extend outside the control frame. At the x=160 drag it previews on, while the public state still reads off until release. The [reverse](toggle-reverse/frames.json) run keeps the on preview at x=160 before switching off at x=151.
- In [small](toggle-near/frames.json) and [short-of-center](toggle-159/frames.json) movements the stream reports no additional complete frame between x=155 or x=159 and the next event. Releasing at [155](toggle-155/frames.json) or [159](toggle-159/frames.json) toggles on. [Crossing and returning](toggle-return/frames.json) previews on and then off, with a final off state. A model that changes preview at the midpoint and treats movement without any changed preview as a click explains these trials. Other positions and speeds remain untested.
- Short [slider](slider-click/frames.json) and [switch](toggle-click/frames.json) clicks released after about 75 ms show an interrupted effect. In the first 150 ms the lowest sampled green at the initial thumb center is 99 for the slider and 206 for the switch. The switch still changes state.

## Reproduction

Run in a logged-in macOS 26 session with Xcode. Use a new output root. The program briefly brings its own test window forward. The analysis expects the same display scale, geometry and filenames. The executable inherits the system accent and accessibility settings.

```sh
swiftc -parse-as-library -target "$(uname -m)-apple-macosx26.0" reference/measurements/held/Held.swift -o build/held-native
out=$(mktemp -d build/held-native-XXXXXX)
build/held-native "$out/slider-dark" --slider --dark
build/held-native "$out/slider-light" --slider
build/held-native "$out/toggle-dark" --dark
build/held-native "$out/toggle-light"
build/held-native "$out/slider-click" --slider --dark --click
build/held-native "$out/toggle-click" --dark --click
build/held-native "$out/toggle-near" --dark --near
build/held-native "$out/toggle-reverse" --dark --reverse
build/held-native "$out/toggle-155" --dark --drag=155
build/held-native "$out/toggle-159" --dark --drag=159
build/held-native "$out/toggle-return" --dark --drag=160,151
.venv/bin/python reference/measurements/held/analyze.py "$out"/* > build/held-native-repeat.json
```

Run the analysis without arguments to recompute the archive. The three explicit drag paths were added after the initial eight recordings. All use the same event and capture methods.
