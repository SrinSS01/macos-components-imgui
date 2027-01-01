# MacUI

MacUI is an experimental C++20 component library with a Vulkan desktop showcase and a WebGPU browser build measured against macOS 26.5.2 build 25F84. It draws its own controls, uses Dear ImGui for interaction and submission, and samples the live scene for glass. A separate Swift application supplies AppKit and SwiftUI test images.

**Fidelity is incomplete.** See the [full-frame comparisons](docs/visual-fidelity.md), [switch motion](docs/motion.md) and [component coverage](docs/component-coverage.json) before choosing a component. Status applies only to recorded conditions. No widget is certified pixel-perfect.

**[Open the live demo](https://srinss01.github.io/macos-components-imgui/)** · [SDK releases](https://github.com/SrinSS01/macos-components-imgui/releases) · [Build the showcase](#build-and-run) · [Use the SDK](#sdk-quick-start) · [Widget API](docs/architecture.md#widget-contracts)

![Vulkan showcase with the live glass editor](docs/showcase.png)

## Build and run

Choose a [CMake preset](CMakePresets.json) from the repository root. Both use CMake 3.24 or newer, Ninja, Python 3.9 or newer for asset embedding, and C++20. Run `cmake --list-presets` to see them. Each has its own Release build directory, so switching targets preserves the other build.

| Preset | Renderer | Output |
|---|---|---|
| `desktop` | SDL3 + Vulkan | `build-desktop/showcase` (`.exe` on Windows) |
| `web` | WebAssembly + WebGPU, WebGL 2 or software | `build-web/site/` |

CMake fetches the pinned Dear ImGui revision on first configure. To use a matching local checkout, append `-DIMGUI_DIR="$PWD/../imgui"` to either configure command.

### Desktop

Install a C++20 compiler, SDL3, FreeType, libpng, Vulkan headers and loader, a compatible driver and glslangValidator or glslang. Install spirv-val to validate both shaders during generation. A Vulkan surface and a running desktop are required even for hidden captures. macOS uses MoltenVK. For rounded Linux windows install the X11, Xext and Wayland client development packages before configuring (on Debian or Ubuntu, `libx11-dev libxext-dev libwayland-dev pkg-config`). See [dependency versions and licensing](docs/dependencies.md) and [platform requirements](docs/platforms.md).

```sh
cmake --preset desktop
cmake --build --preset desktop
ctest --preset desktop
./build-desktop/showcase
```

Keep the source tree available to the desktop showcase for the reference browser and photo. The library does not require a reference archive. For another generator, the original `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release` and `cmake --build build --config Release` workflow still works. Adjust the executable path accordingly.

### Browser

Install Python 3, Node.js 20 or newer with npm, and [emsdk](https://github.com/emscripten-core/emsdk). From the SDK directory, install and activate the tested Emscripten version.

```sh
./emsdk install 4.0.23
./emsdk activate 4.0.23
source ./emsdk_env.sh
```

Activate the SDK in each new build shell (use `emsdk_env.bat` in Windows Command Prompt). Return to the MacUI repository root in that shell. The first build downloads FreeType and shader tools. No desktop graphics libraries are required.

```sh
cmake --preset web
cmake --build --preset web
python3 -m http.server 8765 --bind 127.0.0.1 --directory build-web/site
```

Open [the showcase](http://127.0.0.1:8765/) or [Scroll Edge in dark mode](http://127.0.0.1:8765/?page=Scroll%20Edge&appearance=dark). Serve the entire `build-web/site/` directory together. Opening the HTML file directly won't load the WebAssembly and assets.

The footer identifies the active renderer. The showcase tries WebGPU first, then WebGL 2, then software rendering on the CPU. The last option is slow. To test a specific renderer, append `?renderer=webgpu`, `?renderer=webgl2` or `?renderer=software` to the URL. Omit the parameter for automatic selection.

**Testing from another device.** The command above listens on this computer only. On a trusted private network, you can instead bind the server to your computer’s LAN address and open that address on the other device. An HTTP address like `http://192.168.1.9:8000/` normally triggers a fallback. For WebGPU, use trusted HTTPS or serve the build on the viewing device’s own localhost. See [secure contexts](https://developer.mozilla.org/en-US/docs/Web/Security/Defenses/Secure_Contexts).

The browser uses embedded Inter and the built-in silent player demo. Local movie playback and native capture tools remain desktop features. Comparison displays archived macOS and Vulkan results. See [WebGPU rendering, tests and limitations](docs/webgpu.md).

### Fonts

**No font setup is required.** Windows, Linux and the browser load embedded [Inter Regular and Bold](docs/typography-inter.png). The native macOS build uses the installed San Francisco faces through Core Text. The repository does not contain Apple’s font files. If you previously set `MACUI_FONT`, remove it to use these defaults. A nonempty value still overrides the showcase font with your own readable TTF. See [font sources and redistribution notices](docs/dependencies.md#fonts-illustrations-and-captures).

## Video player

Open **Video Player** in the sidebar or start directly on the [player page](docs/video-tv.png).

```sh
./build-desktop/showcase --page "Video Player"
./build-desktop/showcase --video "/path/to/movie.mp4"
```

The first command runs a built-in silent animation. For local movies, install the FFmpeg development libraries and pkg-config before configuring CMake. With those available, choose **Open Movie…** or drop a file onto the window. Press **Space** to play, drag the timeline to seek, use **M** to mute and click the diagonal arrows beside Share to toggle full screen (**F**). The lower-right buttons select subtitles and audio tracks. Right-click the picture for playback speed and looping. Picture in Picture switches to the mini-player.

To supply your own tracks, implement [MacUI::TrackProvider](include/macui/player_tracks.hpp) and attach it once when you open a source.

```cpp
player.trackProvider = std::make_shared<MyTracks>();
```

Your provider supplies both menus, handles track changes by stable ID and can return timed captions. See the [adapter example](docs/player.md#track-provider) and [working showcase providers](apps/showcase/track_providers.hpp).

See the [desktop overlay, SDK example and visual comparisons](docs/player.md) for the reusable SDK and the limits of the measurements.

## SDK quick start

This example draws a sound settings panel. Turn off **Play sounds** to disable the volume slider. Click **Reset** to restore both defaults.

### 1. Link MacUI

Choose one of the following setups after defining your executable. Replace `my_app` with your target name. MacUI includes Dear ImGui and its SDL3 and Vulkan backends, so build only one copy of ImGui.

**Prebuilt desktop SDK** — Download the matching [release ZIP](https://github.com/SrinSS01/macos-components-imgui/releases) for Windows x64 (MSVC), Linux x64, macOS arm64 or macOS x64. Install SDL3, Vulkan and FreeType development packages. Extract the archive and configure your project with `-DMacUI_DIR=/path/to/extracted-sdk/lib/cmake/MacUI`. Each SDK contains the static libraries, headers, compiled shaders, notices and a [small test application](tests/package/main.cpp).

```cmake
find_package(MacUI CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE MacUI::macui)
```

**From source** — Place `macos-imgui/` beside your app’s `CMakeLists.txt`.

```cmake
add_subdirectory(macos-imgui EXCLUDE_FROM_ALL)
target_compile_features(my_app PRIVATE cxx_std_20)
target_link_libraries(my_app PRIVATE macui)
```

### 2. Register fonts once

After `ImGui::CreateContext()`, call this on an empty atlas before the first frame. The showcase already does this for you.

```cpp
#include <macui/typography.hpp>

void setupFonts() {
    MacUI::addDefaultFonts(ImGui::GetIO().Fonts);
}
```

To use Inter everywhere, call `MacUI::addEmbeddedFonts` instead. Ship [Inter’s license](src/typography/inter/LICENSE.txt) with applications containing the fonts.

### 3. Draw controls in an ImGui window

Call `drawSettings()` after `ImGui::NewFrame()` and before `ImGui::Render()`. The example uses the host’s ImGui window, so moving or scrolling it moves the controls. Your app owns the window backend, Vulkan setup and submission.

```cpp
#include <macui/selection.hpp>

void drawSettings() {
    static MacUI::Context ui;
    static bool sound = true;
    static float volume = 0.5f;

    if (ImGui::Begin("Audio")) {
        ui.beginInWindow();
        ui.theme.dark = true;
        ui.text("Play sounds");
        ImGui::SameLine();
        ui.toggle("sound", sound);

        ui.disabled = !sound;
        ImGui::SetNextItemWidth(216);
        MacUI::slider(ui, "volume", volume);
        ui.disabled = false;

        if (ui.button("reset", "Reset", MacUI::Style::Prominent)) {
            sound = true;
            volume = 0.5f;
        }
        ui.end();
    }
    ImGui::End();
}
```

### Choosing coordinates

Inside a visible window or child, use `ui.beginInWindow()` and `ui.end()`. The short forms above advance the ImGui cursor. Every existing widget that takes a `Rect` also accepts these helpers.

| Expression | Placement |
|---|---|
| `ui.next(0, 28)` | Reserve a 28 pt row using the remaining width |
| `ui.local({12, 8, 80, 24})` | Offset from the cursor where you called `beginInWindow()` |
| `panel.relative({12, 8, 80, 24})` | Offset from the top left of any `MacUI::Rect panel` |

Only `next` advances the cursor among these three helpers. For the original full-screen canvas, keep using `ui.begin(ImGui::GetTime())` and explicit screen rectangles. See [layout and clipping](docs/architecture.md#window-relative-layout) and [glass callback setup](docs/architecture.md#vulkan-material-integration).

### Back and Forward

Use the paired control with your own history. Include `<macui/window.hpp>` and call this inside the same drawing scope.

```cpp
auto action = MacUI::navigation(ui, "history", ui.next(73, 36), canBack, canForward);
```

Pass two booleans to enable each direction. Handle `MacUI::NavigationAction::Back`, `Forward` or `None`. See [the showcase implementation](apps/showcase/dashboard.cpp) for an example with history stacks.

## Explore the showcase

Open **Components → Icons** to browse the 8,533 icons in **Forma Symbols 2.0**. The desktop showcase, web build and installed C++ SDK include Light, Regular, Medium, Semibold and Bold. Choose a weight, click a tile and use **Copy C++** to draw it in your own app.

```cpp
#include <macui/icons.hpp>

// Inside a MacUI frame
MacUI::icons().draw(ui, "square.and.arrow.up", ui.next(24, 24),
                    ui.theme.ink(), MacUI::IconWeight::Medium);
```

Use `MacUI::bundledIcons()` to enumerate the catalogue. Try searching for `U+F0854` to find `zzz`. The five TrueType faces are built into the library. You can build and run without a separate SF Recreate checkout or installed icon fonts. See the [icon guide](docs/icons.md) and the [font notice](src/icons/forma/NOTICE.txt).

Select a page to enable [**Back**](docs/navigation.png). Returning to a previous page enables **Forward**. Choosing a new destination clears the forward history. Use **⌘[** and **⌘]** on macOS or **Alt+Left** and **Alt+Right** elsewhere. The [file chooser](docs/navigation-files.png) on the Windows page keeps its own folder history.

The desktop showcase hides the system title bar and caption buttons. Windows 11 uses native DWM rounding when available. Linux uses desktop-specific corner masks on X11 and Wayland. Maximized Windows and Linux windows have square corners. macOS retains its 26 pt corners and native shadow when zoomed. Fullscreen is square. See [corner behavior and fallbacks](docs/platforms.md#borderless-showcase).

When the showcase is windowed, the traffic lights close, minimize and zoom or restore the window. Drag an empty part of the header to move it, or drag an edge or corner to resize. In the browser the three lights are decorative.

Click the sidebar icon opposite the traffic lights or press **Control–Command–S** on macOS (**Ctrl–Alt–S** elsewhere). Drag the pane’s right edge to resize. After collapse the button stays beside the page title. On shorter windows the list progressively blurs behind the pinned search field and MacUI footer. See the [sidebar example and motion measurements](docs/sidebar.md).

Open **Laboratory → Sidebar Glass** or run `./build-desktop/showcase --page "Sidebar Glass"`. Drag or scroll the gallery into the actual navigation pane. Play sweeps it back and forth. Switch to Red, Green, Blue or Photo to isolate a single source. [Near the edge](docs/sidebar-lab.png) · [Underneath](docs/sidebar-under.png) · [Native comparison](docs/sidebar.md#material-and-motion)

Open **Laboratory → Scroll Edge** or run `./build-desktop/showcase --page "Scroll Edge"`. Press **Play** to move artwork under the title and history controls. Switch between **Scroll**, **Opaque** and **Blur** without losing your place. See [the SDK example and measurements](docs/scroll-edge.md).

Open **Dialogs** or run `./build-desktop/showcase --page Dialogs`. Switch between moving waves, a photo, color stripes and a solid backdrop. Try **Alert** with the accent swatches, then **Confirmation** for a destructive action. See the [SDK example and native comparisons](docs/dialogs.md).

Press or drag a slider or switch to reveal its glass thumb. See the [native observations and Vulkan comparisons](docs/thumbs.md).

Search the sidebar for a control family or open Catalogue to filter 38 live samples. In Liquid Glass, change the backdrop, pause playback, press the material, switch between single, merged and overlapping shapes, and select a render stage. Appearance changes the presentation and accessibility flags. The size menu applies to the button and switch demonstrations. Preview zoom is independent of the detected display scale. Motion plots the native switch samples against a spring. Comparison shows the last archived run. Reload after regenerating the reports.

![Native and Vulkan comparison view](docs/comparison.png)

## Reproduce the evaluation

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r tools/visual-diff/requirements.txt
.venv/bin/python -m unittest discover -s tests/visual -v
.venv/bin/python -m unittest discover -s tests/animation -v
./build-desktop/showcase --page 0 --frames 100 --output build-desktop/lab.png
./build-desktop/showcase --sample button --output build-desktop/button.png
.venv/bin/python tools/capture/regress.py --build build-desktop
.venv/bin/python tools/visual-diff/coverage.py
.venv/bin/python tools/capture/switch.py --build build-desktop --keep-all
.venv/bin/python tests/animation/verify.py
```

For isolated experiments, pass `--output build/trial` to regress.py. Its default updates the archived Vulkan results. Add `--gate` to either capture script to fail on measured discrepancies. Successful capture alone does not indicate a tolerance pass. See the [metric definitions](docs/metrics.md), [native capture instructions](docs/native.md), [evidence ledger](docs/evidence.md) and [progress and open work](docs/progress.md).

Configure with `-DMACUI_GPU_TESTS=ON` to add a Vulkan CTest that reuses one Vulkan host for mixed capture jobs. It checks repeated images, field activation, switch layout and malformed job handling. Use `.venv/bin/python tools/capture/benchmark.py --build build-desktop` for timestamp measurements. [Recorded results](docs/platforms.md) include limitations of this method.

## Publishing

[Live demo](https://github.com/SrinSS01/macos-components-imgui/actions/workflows/pages.yml) rebuilds the Emscripten site on changes to `main` that affect the build. Only `build-web/site/` is uploaded to [GitHub Pages](https://srinss01.github.io/macos-components-imgui/).

[Desktop SDK](https://github.com/SrinSS01/macos-components-imgui/actions/workflows/release.yml) builds all four desktop packages and tests a separate CMake application against each installation. Use **Run workflow** on `main` to download preview artifacts without publishing a release.

To publish, push a new version tag on the intended commit. Replace the example version with the one you intend to release.

```sh
git tag -a v1.2.3 -m "MacUI v1.2.3"
git push origin v1.2.3
```

A tag such as `v1.2.3-rc.1` creates a prerelease. The workflow waits for every platform to pass before creating the GitHub Release with four SDK ZIPs, generated notes and `SHA256SUMS.txt`. Let the workflow create the release for the tag.
