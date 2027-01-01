# Dependencies and assets

The versions below describe the reference Mac. The build pins Dear ImGui. Other entries identify packages observed on that host. See [CMakeLists.txt](../CMakeLists.txt) and the [shader build](../src/materials/CMakeLists.txt) for the build contract. This inventory records provenance and upstream terms. It does not grant rights to third-party materials or choose a license for the project's own code.

## Library and showcase

| Dependency | Observed version and use | License source |
|---|---|---|
| Dear ImGui | [e0a2f6dea98f76a793a6e62a2bdb7ee9b29f5add](https://github.com/ocornut/imgui/tree/e0a2f6dea98f76a793a6e62a2bdb7ee9b29f5add), 1.93.0 WIP. Core, backends and FreeType loader. The showcase bootstrap adapts its SDL3/Vulkan example. | MIT, © 2014–2026 Omar Cornut. The [included notice](../LICENSE.imgui) accompanies the adapted source. Preserve it with redistributions. |
| FFmpeg | Optional for showcase file playback. The local 9.0.2 shared build reports `--enable-gpl` and `--enable-version3`. No FFmpeg library, executable, or movie file is bundled. | [FFmpeg license and build considerations](https://ffmpeg.org/legal.html). Check the specific build before distributing a linked binary. Configure with `-DMACUI_FFMPEG=OFF` to omit it. |
| SDL3 | 3.4.16. Platform window, input, clipboard, IME and Vulkan surface. | [zlib license](https://github.com/libsdl-org/SDL/blob/main/LICENSE.txt), © 1997–2026 Sam Lantinga in the tested package. |
| FreeType | 2.15.0. Glyph rasterization and variable font axes. | [FreeType License or GPLv2 or later](https://freetype.org/license.html). See the [FreeType Project License](https://raw.githubusercontent.com/freetype/freetype/master/docs/FTL.TXT) and module-specific notices in the package. |
| Vulkan Headers | 1.4.363.0. Compile-time C interface. | [Apache 2.0 and MIT choices by file](https://github.com/KhronosGroup/Vulkan-Headers/blob/main/LICENSE.md). |
| Vulkan Loader | 1.4.363.0. Dispatch to the local Vulkan implementation. | [Apache 2.0 with exceptions by file](https://github.com/KhronosGroup/Vulkan-Loader/blob/main/LICENSE.txt). |
| MoltenVK | 1.4.2. Vulkan implementation used on this Mac. Windows and Linux builds can use platform Vulkan implementations. | [Apache 2.0](https://github.com/KhronosGroup/MoltenVK/blob/main/LICENSE). |
| libpng | 1.6.59. Optional capture and comparison features of the showcase. Required at project configuration. | [PNG Reference Library License version 2](https://github.com/pnggroup/libpng/blob/libpng16/LICENSE). |
| zlib | The macOS showcase links the system libz alongside libpng. | [zlib license](https://zlib.net/zlib_license.html). |

Portions of this software are copyright © 2026 The [FreeType Project](https://freetype.org/). All rights reserved.

The macOS link check used `otool -L build/showcase`. It identified SDL3, libpng, FreeType, the Vulkan loader, Core Text, Core Graphics, Core Foundation, libz, libc++ and libSystem. MoltenVK is reached through the Vulkan loader. Independently built binaries can resolve a different set of libraries. Check each distribution's actual binaries, accompanying licenses and transitive dependencies, including platform drivers. A Homebrew installation is a local development environment, not a self-contained application bundle.

## Build and evaluation tools

- CMake 4.4.4 was installed. The build declares 3.24 as the minimum. The C++ host uses a C++20 compiler and standard library. The native reference program separately uses Swift, AppKit, SwiftUI and ScreenCaptureKit. See [native capture](native.md).
- [glslang](https://github.com/KhronosGroup/glslang/blob/main/LICENSE.txt) 16.7.0 compiles the original GLSL to SPIR-V. Its core and preprocessor carry different notices. [SPIRV-Tools](https://github.com/KhronosGroup/SPIRV-Tools/blob/main/LICENSE), Apache 2.0, version 1.4.363.0 in the tested package, supplies optional `spirv-val`. The compiler and validator executables are build tools. The library embeds the generated shader words.
- The Khronos validation layer from the local 1.4.357.0 package and `vulkaninfo` are development aids. The layer is loaded by the test environment. It is absent from the library link. See the [validation layer repository](https://github.com/KhronosGroup/Vulkan-ValidationLayers).
- [Python requirements](../tools/visual-diff/requirements.txt) and [tested versions](../tools/visual-diff/versions-tested.txt) cover the comparison and fitting scripts. The installed NumPy distribution declares BSD-3-Clause, 0BSD, MIT, zlib and CC0 contributions. Pillow declares MIT-CMU. SciPy and scikit-image include BSD terms and separate bundled notices. Consult each wheel's metadata and license files before packaging the Python environment. The host does not embed Python.
- [REA](https://github.com/wolfcatalyst/reverse-engineer-anything) supplied static Mach-O inspection. The [metal2vulkan probe](evidence.md) used [revision 83d11b1](https://github.com/steelbrain/metal2vulkan/tree/83d11b129c8bc461b222707fdae2a4f41af844af) under its upstream GPL-2.0-or-later or LGPL-3.0-or-later license choices. Neither tool is a runtime dependency. No translated Apple shader enters the build.

## Fonts, illustrations and captures

The [default font API](../include/macui/typography.hpp) registers regular and bold faces in an empty Dear ImGui atlas. The showcase calls `MacUI::addDefaultFonts` when `MACUI_FONT` is unset or empty. An explicit override must name an authorized, readable font file. The single-file override uses FreeType with synthetic bold. A different font changes geometry, ink coverage and comparison results.

| Host | Default source |
|---|---|
| macOS | Locally installed system and emphasized faces via public Core Text APIs. No Apple font files are packaged. |
| Windows, Linux and macOS with `-DMACUI_CORETEXT=OFF` | Inter Regular and Bold compiled into the library and loaded from memory by FreeType. |

The two unmodified TTF files in [src/typography/inter](../src/typography/inter) come from `extras/ttf/` in the [Inter 4.1 release](https://github.com/rsms/inter/releases/tag/v4.1), © 2016 The Inter Project Authors. SHA-256 of `Inter-4.1.zip` is `9883fdd4a49d4fb66bd8177ba6625ef9a64aa45899767dde3d36aa425756b11e`. The [SIL Open Font License 1.1 and copyright notice](../src/typography/inter/LICENSE.txt) accompany the source. CMake copies this notice beside the showcase as `Inter-LICENSE.txt`. Include the notice with distributions containing Inter, including SDK applications. The [embedding script](../src/typography/embed.cmake) uses local files at build time. There is no runtime font download or installation step.

The showcase draws its own control geometry. The [icon catalogue](icons.md) embeds searchable identifiers and metadata. The SDK and showcase embed five unmodified TrueType faces of Forma Symbols 2.0.0 and a searchable table derived from the supplied SF Recreate catalogue. FreeType renders these icons across platforms. The supplied fonts contain artwork rendered from Apple SF Symbols. See the [font notice](../src/icons/forma/NOTICE.txt), [import script](../tools/icons/forma.py), [hashes](../src/icons/forma/SHA256SUMS) and [Apple’s Xcode and Apple SDKs Agreement, §2.10](https://www.apple.com/legal/sla/docs/xcode.pdf#page=6). Permission to redistribute the fonts separately must be established independently. The separate inventory probe uses AppKit on the reference machine. The [FreeType adapter](../src/typography/optical.cpp) applies its fitted tracking corrections only to the matching local SFNS font when explicitly selected. System-installed fonts remain subject to their own terms.

The [native samples](../reference/screenshots) and [recordings](../reference/recordings) are local test evidence. The comparison view decodes stills for inspection. Normal widgets and glass shaders do not load Apple screenshots. The showcase also reads report images and metadata from source-tree paths. Keep reference, motion and comparison artifacts separate from a redistributable library package and independently review their use before sharing them. The project does not include a license for Apple's visuals or branding.

[coffee.png](../reference/assets/coffee.png) is the original 600 × 400 photograph credited to Rachel Michetti, courtesy of Pikolo Espresso Bar, distributed as CC0 in scikit-image 0.26.0. The local `skimage.data.coffee` documentation identifies the source and dedication. SHA-256 is `cc02f8ca188b167c775a7101b5d767d1e71792cf762c33d6fa15a4599b5a8de7`. It is an independent test backdrop. The Vulkan and AppKit fixtures display the same central area at unit scale.

## Browser build

The web preset was tested with [Emscripten 4.0.23](https://github.com/emscripten-core/emscripten/tree/4.0.23), its FreeType 2.13.3 and zlib 1.3.1 ports, and the public-domain stb_image 2.08 PNG loader supplied in that SDK. The emitted site includes the Emscripten, ImGui and Inter license files, the Forma Symbols notice and [a notice](../apps/web/NOTICE.txt). Browser typography uses embedded Inter on all platforms.

Node.js and npm install [naga-wasi-cli 0.1.0](https://www.npmjs.com/package/naga-wasi-cli/v/0.1.0) from the [lockfile](../tools/webgpu/package-lock.json) during the build. Its package declares MIT OR Apache-2.0. The optional [Playwright](https://github.com/microsoft/playwright) test runner and its browser are development tools.

The browser archive includes native stills for local inspection alongside Vulkan outputs, reports, motion data and the coffee photograph. The usage considerations under [Fonts, illustrations and captures](#fonts-illustrations-and-captures) apply to the entire site, including the data file.
