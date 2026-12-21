# MacUI

MacUI is an experimental C++20 component library and Vulkan showcase measured against macOS 26.5.2 build 25F84. It draws its own controls, uses Dear ImGui for interaction and submission, and samples the live scene for glass. A separate Swift application supplies AppKit and SwiftUI test images.

**Fidelity is incomplete.** See the [full-frame comparisons](docs/visual-fidelity.md), [switch motion](docs/motion.md) and [component coverage](docs/component-coverage.json) before choosing a component. Status applies only to recorded conditions. No widget is certified pixel-perfect.

[Build the showcase](#build-and-run) · [Use the SDK](#sdk-quick-start) · [Widget API](docs/architecture.md#widget-contracts)

![Vulkan showcase with the live glass editor](docs/showcase.png)

## Build and run

Use CMake 3.24 or newer, a C++20 toolchain, SDL3, FreeType, libpng, Vulkan headers and loader, a compatible driver and glslangValidator or glslang. Install spirv-val to validate both shaders during generation. A Vulkan surface and a running desktop are required even for hidden captures. macOS uses MoltenVK. See [dependency versions and licensing](docs/dependencies.md) and [platform requirements](docs/platforms.md).

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j 4
ctest --test-dir build -C Release --output-on-failure
./build/showcase
```

CMake fetches Dear ImGui at the pinned revision. For the existing checkout on the reference host, append `-DIMGUI_DIR="$PWD/../imgui"` when configuring. Multi-configuration generators may place the executable in `build/Release`. Keep the source tree available to the showcase for the reference browser and photo. The library does not require a reference archive.

On macOS the showcase uses the installed regular and bold system fonts through Core Text. Glyphs are cached in the Vulkan atlas at the display density. No Apple font files are bundled. Set `MACUI_FONT` to an authorized readable TTF to use FreeType instead. Leave it unset to see the new rendering. See [light](docs/typography.png) and [dark](docs/typography-dark.png) captures of **Type & Color** and the [measurement report](docs/visual-fidelity.md).

## SDK quick start

This example draws a sound settings panel. Turn off **Play sounds** to disable the volume slider. Click **Reset** to restore both defaults.

### 1. Link MacUI

Place `macos-imgui/` beside your app’s `CMakeLists.txt`. After defining your executable, replace `my_app` with its target name. MacUI already includes Dear ImGui and its SDL3 and Vulkan backends, so build only one copy of ImGui.

```cmake
add_subdirectory(macos-imgui EXCLUDE_FROM_ALL)
target_compile_features(my_app PRIVATE cxx_std_20)
target_link_libraries(my_app PRIVATE macui)
```

### 2. Draw your first controls

Add this function to your app. Call `drawSettings()` once per frame between `ImGui::NewFrame()` and `ImGui::Render()`. Your app owns the window, Vulkan setup and draw submission.

```cpp
#include <macui/selection.hpp>

void drawSettings() {
    static MacUI::Context ui;
    static bool sound = true;
    static float volume = 0.5f;

    ui.begin(ImGui::GetTime());
    ui.fill({12, 12, 256, 144}, MacUI::rgb(0xf6f6f6), 12);
    ui.text({32, 28, 150, 24}, "Play sounds");
    ui.toggle("sound", {194, 28, 54, 24}, sound);

    ui.disabled = !sound;
    MacUI::slider(ui, "volume", {32, 72, 216, 16}, volume);
    ui.disabled = false;

    if (ui.button("reset", {168, 112, 80, 24}, "Reset", MacUI::Style::Prominent)) {
        sound = true;
        volume = 0.5f;
    }
    ui.end();
}
```

The `static` variables preserve animation state and settings across frames. Rectangles use `{x, y, width, height}` in logical points from the top left. The slider writes a value from 0 to 1.

**Try it in the showcase** by pasting the function above `App::draw()` in [dashboard.cpp](apps/showcase/dashboard.cpp). Temporarily replace the body of `App::draw()` with `drawSettings();`, then rebuild and run the showcase.

For the macOS system font, see [font setup](docs/architecture.md#geometry-text-and-input). This example uses solid thumbs. To enable Liquid Glass while pressing or dragging, follow the [Vulkan callback setup](docs/architecture.md#vulkan-material-integration). See the [widget API](docs/architecture.md#widget-contracts) and [field guide](docs/fields.md) for more controls.

## Explore the showcase

Click the sidebar icon next to **MacUI** or press **Control–Command–S** on macOS (**Ctrl–Alt–S** elsewhere). Drag the pane’s right edge to resize. After collapse the button stays beside the page title. See the [sidebar API and motion measurements](docs/sidebar.md).

Press or drag a slider or switch to reveal its glass thumb. See the [native observations and Vulkan comparisons](docs/thumbs.md).

Search the sidebar for a control family or open Catalogue to filter 38 live samples. In Liquid Glass, change the backdrop, pause playback, press the material, switch between single, merged and overlapping shapes, and select a render stage. Appearance changes the presentation and accessibility flags. The size menu applies to the button and switch demonstrations. Preview zoom is independent of the detected display scale. Motion plots the native switch samples against a spring. Comparison shows the last archived run. Reload after regenerating the reports.

![Native and Vulkan comparison view](docs/comparison.png)

## Reproduce the evaluation

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r tools/visual-diff/requirements.txt
.venv/bin/python -m unittest discover -s tests/visual -v
.venv/bin/python -m unittest discover -s tests/animation -v
./build/showcase --page 0 --frames 100 --output build/lab.png
./build/showcase --sample button --output build/button.png
.venv/bin/python tools/capture/regress.py
.venv/bin/python tools/visual-diff/coverage.py
.venv/bin/python tools/capture/switch.py --keep-all
.venv/bin/python tests/animation/verify.py
```

For isolated experiments, pass `--output build/trial` to regress.py. Its default updates the archived Vulkan results. Add `--gate` to either capture script to fail on measured discrepancies. Successful capture alone does not indicate a tolerance pass. See the [metric definitions](docs/metrics.md), [native capture instructions](docs/native.md), [evidence ledger](docs/evidence.md) and [progress and open work](docs/progress.md).

Configure with `-DMACUI_GPU_TESTS=ON` to add a Vulkan CTest that reuses one Vulkan host for mixed capture jobs. It checks repeated images, field activation, switch layout and malformed job handling. Use `.venv/bin/python tools/capture/benchmark.py` for timestamp measurements. [Recorded results](docs/platforms.md) include limitations of this method.
