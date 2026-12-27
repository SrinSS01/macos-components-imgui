# WebGPU showcase

[Build and serve the web preset](../README.md#browser). Use a WebGPU-enabled browser on localhost or HTTPS. Static hosting needs the full contents of `build-web/site`, with `.wasm` served as `application/wasm` and `.js` as JavaScript. Review the [asset notices](dependencies.md#browser-build) before hosting outside a local test environment.

The browser reads `page` and `appearance` once at launch. For example, `/?page=Video%20Player&appearance=dark` opens the built-in animation. The player can expand within the canvas. Local FFmpeg movie import, desktop window operations, native capture and the Vulkan benchmark CLI require the desktop build.

## How a frame reaches the canvas

1. [The browser host](../apps/web/index.html) loads the generated WGSL, creates a WebGPU device and initializes the Emscripten module. It sizes the canvas in physical pixels and scales the desktop layout to fit small windows. [DOM input](../apps/web/input.cpp) maps pointer and wheel events to ImGui and uses a textarea for committed text and composition. Clipboard access depends on browser permissions.
2. [The C++ entry point](../apps/web/main.cpp) runs the shared showcase and SDK. The [WebGPU backend](../src/rendering/webgpu/backend.cpp) streams ImGui meshes, texture updates and clipping rectangles to the [WebGPU renderer](../src/rendering/webgpu/renderer.js). Its custom draw loop lets a glass callback interrupt the current render pass.
3. Each material ends the mesh pass, copies the affected backdrop to a reusable mipmapped texture, downsamples the required levels, and resumes rendering with the previous color contents. This preserves the ordering of overlapping glass and foreground controls. The [shared C++ parameters](../src/materials/material_pass.hpp) determine the copy rectangle, scissor, mip levels and 128-byte material block for both renderers.
4. At build time [the shader tool](../tools/webgpu/material.mjs) replaces Vulkan bindings with a WebGPU uniform block, texture and sampler. It runs Naga on the [same GLSL material](../shaders/glass/material.frag) and checks the resulting WGSL. A source change triggers regeneration. No shader translator ships in the site.
5. The host limits outstanding submissions to two. GPU timings use asynchronous timestamp queries when available. A dash indicates no timing sample. The browser reports an error if no adapter is available or the device is lost.

`showcase.data` contains the photo, motion samples and archived native/Vulkan comparisons staged by [pack_assets.py](../tools/webgpu/pack_assets.py). Rebuild and refresh to update this archive. The Comparison page cannot measure WebGPU fidelity. No WebGPU pixel-equivalence or hardware performance claim has been established.

## Browser smoke test

With the server running on port 8765, install Playwright in a build directory and run from the repository root. These commands use a POSIX shell.

```sh
npm install --prefix build-web/browser --no-save playwright
build-web/browser/node_modules/.bin/playwright install chromium
NODE_PATH="$PWD/build-web/browser/node_modules" node tests/web/smoke.cjs
```

The test requires a WebGPU adapter available to headless Chromium. It opens Liquid Glass, selects Controls, searches for Scroll Edge, verifies that wheel input changes the rows and opens Comparison in dark mode. Inspect `build-web/smoke/` for the resulting screenshots. The script accepts additional Chromium launch arguments for test runners.

The local check used Emscripten 4.0.23 and Playwright Chromium with a SwiftShader software adapter in an isolated test process. Software rendering was slow. The system WKWebView exposed the WebGPU API but returned no adapter. A browser with a working hardware adapter still needs testing.
