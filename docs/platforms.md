# Platforms and measured GPU time

## Runtime contract

The showcase asks for Vulkan 1.1, a graphics queue with presentation support, the swapchain extension and an sRGB nonlinear BGRA8 or RGBA8 UNORM surface with transfer destination usage. The renderer checks the matching snapshot format for optimal sampled reads, linear filtering and both blit directions. It needs 128 bytes of fragment push constants and one combined sampler. Scene images use device-local memory. PNG capture requires a coherent host-visible staging allocation. Timestamp queries are optional for interaction and required for benchmark reporting. The host supports at most eight acquired image slots. It rejects unsupported formats and nonuniform scale. There is no silent substitute renderer.

| Environment | Evidence and open work |
|---|---|
| macOS 26.5.2 25F84 on x86_64 | Built and tested using MoltenVK 1.4.2, AMD Radeon RX Renoir Graphics and a 1920 × 1080 1× 60 Hz display. Portability enumeration and the portability subset extension are enabled when advertised. The Swift reference app is a separate executable. Apple Silicon and Retina require their own tests. |
| Linux | Native Vulkan, SDL3, libpng and FreeType build path. Provide a working X11 or Wayland session and an installed TTF. No Linux build or presentation measurements on this host. |
| Windows | Native Vulkan path. Use the Vulkan SDK, CMake packages for SDL3, libpng and FreeType and a C++20 compiler. Use the chosen configuration's executable directory for Python `--build`. Windows runtime, font selection, DPI and IME remain unverified. |

The showcase needs its source-tree comparison files at runtime. The library and embedded shaders do not depend on the Swift app or metal2vulkan. The optional macOS font adapter uses Core Text, Core Graphics and Core Foundation. The portable path uses FreeType. See [dependencies](dependencies.md). A different font changes both glyph shapes and metrics.

## Measurement procedure

The [benchmark driver](../tools/capture/benchmark.py) starts each page in a separate hidden SDL host. Each run renders 100 frames and requests the last PNG. Query collection starts after frame 20 and reads earlier timestamps on reuse of each fence-protected image slot. Timestamps bracket rendering and the swapchain copy. They exclude final PNG readback, encode, presentation and input-to-display latency. The application computes the middle sorted sample and the sample at floor(0.95 × count). No measurement establishes sustained desktop refresh rate or end-to-end latency.

```sh
export VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation
.venv/bin/python tools/capture/benchmark.py --frames 100 --out build/performance
```

Install the Khronos layer or set `VK_LAYER_PATH` to its manifest directory before enabling it. The 2026-12-21 run used validation layer 1.4.357.0. Logs contained no reported validation errors. The [machine-readable report](gpu.json) records the executable hash, requested layer and 80 collected samples per scene. All dashboard runs used 1140 × 764. The glass fixture used 320 × 160.

| Page | Median GPU ms | p95 GPU ms |
|---|---:|---:|
| Liquid Glass | 1.8770 | 2.0804 |
| Buttons | 1.5120 | 1.7493 |
| Controls | 1.5253 | 1.7404 |
| Text & Pickers | 1.4789 | 1.7503 |
| Menus & Popovers | 1.6930 | 2.0630 |
| Dialogs | 1.4274 | 1.7271 |
| Lists & Tables | 1.4245 | 1.7069 |
| Type & Color | 1.3720 | 1.6273 |
| Motion | 1.4588 | 1.7813 |
| Comparison | 1.6333 | 1.8022 |
| Diagnostics | 1.4813 | 1.7617 |
| Appearance | 1.4302 | 1.7630 |
| Windows | 2.5283 | 2.7842 |
| Catalogue | 1.4253 | 1.7373 |
| Glass fixture | 0.3784 | 0.3805 |

## Development failures

Repeated earlier process launches included a stalled SDL gamepad initialization and a temporary MoltenVK error reporting no Metal device. The GPU was available again after the session resumed. The host now starts only SDL video. The first batch implementation exhausted sampler descriptors. After each completed job the host destroys the ImGui backend, then resets its separate descriptor pool before reuse. The new GPU CTest exercises this sequence. Neither the cause of the earlier driver outage nor its behavior under longer workloads has been established.
