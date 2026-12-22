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
| Liquid Glass | 0.8520 | 0.8872 |
| Buttons | 0.6410 | 0.6786 |
| Controls | 0.6475 | 0.6943 |
| Text & Pickers | 0.6436 | 0.6975 |
| Menus & Popovers | 0.8341 | 0.8632 |
| Dialogs | 0.6349 | 0.6648 |
| Lists & Tables | 0.6472 | 0.6798 |
| Type & Color | 0.6342 | 0.6801 |
| Motion | 0.6516 | 0.7153 |
| Comparison | 1.1968 | 1.6652 |
| Diagnostics | 0.6384 | 0.6844 |
| Appearance | 0.6574 | 0.7070 |
| Windows | 1.2206 | 1.4652 |
| Catalogue | 0.6379 | 0.6650 |
| Glass fixture | 0.1495 | 0.1939 |

## Development failures

Repeated earlier process launches included a stalled SDL gamepad initialization and a temporary MoltenVK error reporting no Metal device. The GPU was available again after the session resumed. The host now starts only SDL video. The first batch implementation exhausted sampler descriptors. After each completed job the host destroys the ImGui backend, then resets its separate descriptor pool before reuse. The new GPU CTest exercises this sequence. Neither the cause of the earlier driver outage nor its behavior under longer workloads has been established.
