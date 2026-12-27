#pragma once
#include <imgui.h>
#include "../../materials/material_pass.hpp"

namespace MacUI::Software {
void begin(int w, int h, ImVec2 scale);
void draw(const ImDrawList &, const ImDrawCmd &, int x, int y, int right, int bottom);
void glass(const detail::MaterialPass &);
void end();
}
