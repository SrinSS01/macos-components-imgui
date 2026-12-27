# WebGPU showcase

[Build and serve the web preset](../README.md#browser). Use localhost or trusted HTTPS for WebGPU. Static hosting needs the full contents of `build-web/site`, with `.wasm` served as `application/wasm` and `.js` as JavaScript. Review the [asset notices](dependencies.md#browser-build) before hosting outside a local test environment.

The browser reads `page` and `appearance` once at launch. For example, `/?page=Video%20Player&appearance=dark` opens the built-in animation. The player can expand within the canvas. Local FFmpeg movie import, desktop window operations, native capture and the Vulkan benchmark CLI require the desktop build.

## Renderer selection

Automatic startup tries WebGPU, WebGL 2 and WebAssembly software rendering in that order. The footer reports the active renderer. Inspect `document.body.dataset.fallback` in the console for startup errors. The query parameter `renderer` accepts `auto`, `webgpu`, `webgl2` or `software`. Selecting an explicit backend disables retries with another renderer. To diagnose connection problems, check `window.isSecureContext` on the viewing device. A phone visiting the computer's plain HTTP LAN address lacks the secure context required for [WebGPU adapter requests](https://developer.mozilla.org/en-US/docs/Web/API/GPU/requestAdapter).

- [WebGL 2](../src/rendering/webgpu/webgl.js) uses the same draw stream, clipped copies and shader via GLSL ES 3.00 and a std140 uniform block. A final flipped framebuffer blit lets the material use its original screen coordinates. The site must include `webgl.js` and `material.frag`.
- [Software](../src/rendering/webgpu/software.cpp) rasterizes ImGui triangles and samples the live mip chain in WebAssembly. Canvas 2D displays the resulting RGBA buffer. A [small build step](../tools/webgpu/software.py) adapts the current material's GLSL subset to Clang vector operations. Changes to GLSL syntax, uniforms or built-ins may require changes to that adapter. The CPU path caps the longest canvas dimension at 4096 and can run at only 1–2 fps on a desktop-sized window. GPU timing is unavailable on both fallback paths.

## How a WebGPU frame reaches the canvas

1. [The browser host](../apps/web/index.html) loads the generated WGSL, creates a WebGPU device and initializes the Emscripten module. It sizes the canvas in physical pixels and scales the desktop layout to fit small windows. [DOM input](../apps/web/input.cpp) maps pointer and wheel events to ImGui and uses a textarea for committed text and composition. Clipboard access depends on browser permissions.
2. [The C++ entry point](../apps/web/main.cpp) runs the shared showcase and SDK. The [WebGPU backend](../src/rendering/webgpu/backend.cpp) streams ImGui meshes, texture updates and clipping rectangles to the [WebGPU renderer](../src/rendering/webgpu/renderer.js). Its custom draw loop lets a glass callback interrupt the current render pass.
3. Each material ends the mesh pass, copies the affected backdrop to a reusable mipmapped texture, downsamples the required levels, and resumes rendering with the previous color contents. This preserves the ordering of overlapping glass and foreground controls. The [shared C++ parameters](../src/materials/material_pass.hpp) determine the copy rectangle, scissor, mip levels and 128-byte material block for both renderers.
4. At build time [the shader tool](../tools/webgpu/material.mjs) replaces Vulkan bindings with a WebGPU uniform block, texture and sampler. It runs Naga on the [same GLSL material](../shaders/glass/material.frag) and checks the resulting WGSL. A source change triggers regeneration. No shader translator ships in the site.
5. The host limits outstanding submissions to two. GPU timings use asynchronous timestamp queries when available. A dash indicates no timing sample. Fallback selection happens at startup. Reload after device loss.

`showcase.data` contains the photo, motion samples and archived native/Vulkan comparisons staged by [pack_assets.py](../tools/webgpu/pack_assets.py). Rebuild and refresh to update this archive. The Comparison page cannot measure WebGPU fidelity. No WebGPU pixel-equivalence or hardware performance claim has been established.

## Browser smoke test

With the server running on port 8765, install Playwright in a build directory and run from the repository root. These commands use a POSIX shell.

```sh
npm install --prefix build-web/browser --no-save playwright
build-web/browser/node_modules/.bin/playwright install chromium
NODE_PATH="$PWD/build-web/browser/node_modules" node tests/web/smoke.cjs
```

The test opens Liquid Glass, selects Controls, searches for Scroll Edge, verifies that wheel input changes the rows and opens Comparison in dark mode. Inspect `build-web/smoke/` for the screenshots. The script accepts additional Chromium launch arguments. Use the following cases to simulate unavailable browser features and assert the selected backend.

```sh
export NODE_PATH="$PWD/build-web/browser/node_modules"
MACUI_NO_ADAPTER=1 MACUI_EXPECT_RENDERER=webgl2 node tests/web/smoke.cjs
MACUI_NO_ADAPTER=1 MACUI_NO_WEBGL=1 MACUI_EXPECT_RENDERER=software node tests/web/smoke.cjs
# On a browser with a WebGPU adapter
MACUI_EXPECT_RENDERER=webgpu node tests/web/smoke.cjs
```

## Comparison with Dear ImGui

The upstream [GLFW WebGPU example](https://github.com/ocornut/imgui/tree/e0a2f6dea98f76a793a6e62a2bdb7ee9b29f5add/examples/example_glfw_wgpu) was built unmodified with its `Makefile.emscripten` and Emscripten 4.0.23. It uses Emdawnwebgpu to call the browser's default adapter request. MacUI calls the browser directly and also tries compatibility mode.

| Local test | Upstream example | MacUI |
|---|---|---|
| Headless Chromium with a null adapter | Adapter assertion at main.cpp line 311 | WebGL 2 rendered the showcase |
| Headless Chromium with SwiftShader WebGPU enabled | Demo rendered | WebGPU rendered the showcase |
| Safari on the test Mac | Untested | No WebGPU adapter, lost WebGL context, software rendered Controls and navigated to Liquid Glass |

Chromium also loaded the showcase over a plain HTTP LAN address in a simulated 390 × 844 touch viewport. WebGL 2 was selected and a tap changed the page. Hardware WebGPU, Windows Chrome and physical iOS Brave remain unverified. Browser comparisons do not establish native pixel equivalence.
