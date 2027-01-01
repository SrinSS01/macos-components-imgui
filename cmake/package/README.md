# MacUI C++20 desktop SDK

Use the Release build with an ABI-compatible C++ compiler and the development packages for SDL3, Vulkan and FreeType. macOS also uses Core Text and Core Graphics. Windows uses the dynamic MSVC runtime (/MD). The SDK includes the matching Dear ImGui headers and static library, both desktop backends, the Vulkan material archive with compiled shaders and embedded Inter. The static library embeds all 8,533 Forma Symbols in Light, Regular, Medium, Semibold and Bold. No external icon files or font installation are needed. Link one target in your project.

```cmake
find_package(MacUI CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE MacUI::macui)
```

Pass the absolute path of this extracted folder as `-DMacUI_DIR=/path/to/sdk/lib/cmake/MacUI` when configuring, adjusting the path to the package directory as shown. Build the included example from this directory to check installation.

```sh
cmake -S example -B build -DCMAKE_BUILD_TYPE=Release -DMacUI_DIR="$PWD/lib/cmake/MacUI"
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The example checks the catalogue count, resolves `zzz` at U+F0854 and draws two icons without opening a window. To enumerate icons, use `MacUI::bundledIcons()` from `<macui/icons.hpp>`. See the [project README](https://github.com/SrinSS01/macos-components-imgui#sdk-quick-start) for integration. Retain the notices in `share/MacUI` with redistributions. See the [dependency inventory](https://github.com/SrinSS01/macos-components-imgui/blob/main/docs/dependencies.md) for additional terms.
