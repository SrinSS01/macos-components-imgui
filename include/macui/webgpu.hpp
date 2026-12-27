#pragma once
#include <imgui.h>

namespace MacUI::WebGPU {
// Requires the browser renderer in src/rendering/webgpu/renderer.js, supplied
// as the Emscripten module's macuiRenderer. One canvas per module.
void init();
void glass(const ImDrawList *, const ImDrawCmd *);
void render(ImDrawData &);
} // namespace MacUI::WebGPU
