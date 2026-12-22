# Platforms and measured GPU time

## Runtime contract

The showcase asks for Vulkan 1.1, a graphics queue with presentation support, the swapchain extension and an sRGB nonlinear BGRA8 or RGBA8 UNORM surface with transfer destination usage. The renderer checks the matching snapshot format for optimal sampled reads, linear filtering and both blit directions. It needs 128 bytes of fragment push constants and one combined sampler. Scene images use device-local memory. PNG capture requires a coherent host-visible staging allocation. Timestamp queries are optional for interaction and required for benchmark reporting. The host supports at most eight acquired image slots. It rejects unsupported formats and nonuniform scale. There is no silent substitute renderer.

| Environment | Evidence and open work |
|---|---|
| macOS 26.5.2 25F84 on x86_64 | Tested with MoltenVK 1.4.2. The archived native comparison used AMD Radeon RX Renoir Graphics at 1×. The latest performance run used NVIDIA GeForce GTX 1650 through NVMTL and NVK. Portability enumeration and the portability subset extension are enabled when advertised. The Swift reference app is a separate executable. Apple Silicon and Retina require their own tests. |
| Linux | Native Vulkan, SDL3, libpng and FreeType build path. Provide a working X11 or Wayland session. No Linux build or presentation measurements on this host. |
| Windows | Native Vulkan path. Use the Vulkan SDK, CMake packages for SDL3, libpng and FreeType and a C++20 compiler. Use the chosen configuration's executable directory for Python `--build`. Windows runtime, font selection, DPI and IME remain unverified. |

The showcase needs its source-tree comparison files at runtime. The library and embedded shaders do not depend on the Swift app or metal2vulkan. The optional macOS font adapter uses Core Text, Core Graphics and Core Foundation. Windows, Linux and macOS builds configured with `-DMACUI_CORETEXT=OFF` use FreeType with embedded Inter Regular and Bold. They require no installed TTF, font path or environment variable. The portable configuration can be tested on macOS separately from the system-font reference run. See [dependencies](dependencies.md). A different font changes both glyph shapes and metrics.

## Measurement procedure

The [benchmark driver](../tools/capture/benchmark.py) starts each page in a separate hidden SDL host. Each run renders 100 frames and requests the last PNG. Query collection starts after frame 20 and reads earlier timestamps on reuse of each fence-protected image slot. Timestamps bracket rendering and the swapchain copy. They exclude final PNG readback, encode, presentation and input-to-display latency. The application computes the middle sorted sample and the sample at floor(0.95 × count). No measurement establishes sustained desktop refresh rate or end-to-end latency.

```sh
export VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation
.venv/bin/python tools/capture/benchmark.py --frames 100 --out build/performance
```

Install the Khronos layer or set `VK_LAYER_PATH` to its manifest directory before enabling it. The 2026-12-22 run used the NVIDIA device and requested validation layer 1.4.357.0. Logs contained no reported Vulkan validation errors. Some runs emitted `[!] ent == NULL` without additional diagnostic context. The cause remains unresolved. These measurements cannot establish a speedup over the earlier AMD run. The [machine-readable report](gpu.json) records the executable hash, requested layer and 80 collected samples per scene. All dashboard runs used 1140 × 764. The glass fixture used 320 × 160.

| Page | Median GPU ms | p95 GPU ms |
|---|---:|---:|
| Liquid Glass | 0.8499 | 0.9475 |
| Buttons | 0.6369 | 0.6480 |
| Controls | 0.6492 | 0.7406 |
| Text & Pickers | 0.6463 | 0.7020 |
| Menus & Popovers | 0.8319 | 0.8513 |
| Dialogs | 0.6306 | 0.6390 |
| Lists & Tables | 0.6541 | 0.6773 |
| Type & Color | 0.6367 | 0.6682 |
| Motion | 0.6568 | 0.6947 |
| Comparison | 1.1879 | 1.2143 |
| Diagnostics | 0.6346 | 0.6450 |
| Appearance | 0.6595 | 0.6914 |
| Windows | 1.2235 | 1.4351 |
| Catalogue | 0.6376 | 0.6498 |
| Video Player | 1.2617 | 1.3454 |
| Glass fixture | 0.1516 | 0.1577 |

The Video Player row measures a stationary procedural frame and the visible glass controls. In a separate 96-frame smoke run, playback of a local 1920 × 1080 MPEG-4/AAC test file produced 76 GPU samples, median 1.0480 ms and p95 1.9191 ms. The host decoded to 1280 × 720 on the CPU and used SDL's dummy audio driver. GPU queries include the queued texture copy. CPU decode time, staging writes and audio latency are outside the interval.

## Development failures

Repeated earlier process launches included a stalled SDL gamepad initialization and a temporary MoltenVK error reporting no Metal device. The GPU was available again after the session resumed. The host starts SDL video at launch and initializes audio on demand for local movies. The first batch implementation exhausted sampler descriptors. After each completed job the host destroys the ImGui backend, then resets its separate descriptor pool before reuse. The new GPU CTest exercises this sequence. Neither the cause of the earlier driver outage nor its behavior under longer workloads has been established.
