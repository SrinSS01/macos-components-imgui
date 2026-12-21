# MacUI

MacUI is an experimental C++20 component library and Vulkan showcase measured against macOS 26.5.2 build 25F84. It draws its own controls, uses Dear ImGui for interaction and submission, and samples the live scene for glass. A separate Swift application supplies AppKit and SwiftUI test images.

**Fidelity is incomplete.** See the [full-frame comparisons](docs/visual-fidelity.md), [switch motion](docs/motion.md) and [component coverage](docs/component-coverage.json) before choosing a component. Status applies only to recorded conditions. No widget is certified pixel-perfect.

![Vulkan showcase with the live glass editor](docs/showcase.png)

## Build and run

Use CMake 3.24 or newer, a C++20 toolchain, SDL3, FreeType, libpng, Vulkan headers and loader, a compatible driver and glslangValidator or glslang. Install spirv-val to validate both shaders during generation. A Vulkan surface and a running desktop are required even for hidden captures. macOS uses MoltenVK. See [dependency versions and licensing](docs/dependencies.md) and [platform requirements](docs/platforms.md).

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j 4
ctest --test-dir build -C Release --output-on-failure
./build/showcase
```

CMake fetches Dear ImGui at the pinned revision. For the existing checkout on the reference host, append `-DIMGUI_DIR="$PWD/../imgui"` when configuring. Multi-configuration generators may place the executable in `build/Release`. Set `MACUI_FONT` to an authorized readable TTF to override the host default. Keep the source tree available to the showcase for the reference browser and photo. The library does not require a reference archive.

Click the sidebar icon next to **MacUI** or press **Control–Command–S** on macOS (**Ctrl–Alt–S** elsewhere). Drag the pane’s right edge to resize. After collapse the button stays beside the page title. See the [sidebar API and motion measurements](docs/sidebar.md).

Press or drag a slider or switch to reveal its glass thumb. See the [native observations and Vulkan comparisons](docs/thumbs.md).

Search the sidebar for a control family or open Catalogue to filter 38 live samples. In Liquid Glass, change the backdrop, pause playback, press the material, switch between single, merged and overlapping shapes, and select a render stage. Appearance changes the presentation and accessibility flags. The size menu applies to the button and switch demonstrations. Preview zoom is independent of the detected display scale. Motion plots the native switch samples against a spring. Comparison shows the last archived run. Reload after regenerating the reports.

![Native and Vulkan comparison view](docs/comparison.png)

## Use in another application

Link the `macui` CMake target. The host owns the Dear ImGui frame, backend, window and application state. Keep the context and bound values alive across frames. This example runs between ImGui's NewFrame and Render calls.

```cpp
#include <macui/selection.hpp>

struct Inspector {
    MacUI::Context ui;
    bool audio = true;
    float level = 0.5f;

    bool draw(double seconds) {
        ui.begin(seconds);
        ui.text({20, 20, 140, 24}, "Play sounds");
        ui.toggle("sound", {180, 20, 54, 24}, audio);
        ui.disabled = !audio;
        MacUI::slider(ui, "level", {20, 68, 214, 16}, level);
        ui.disabled = false;
        bool save = ui.button("save", {155, 104, 79, 24}, "Save",
                              MacUI::Style::Prominent);
        ui.end();
        return save;
    }
};
```

[Public widget contracts and Vulkan integration](docs/architecture.md) describe IDs, clipping, lifetimes, keyboard focus and the extra callback required by glass. The [field guide](docs/fields.md) covers editing. See [the material study](docs/glass.md) for shader inputs, optical fits and debug modes.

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
