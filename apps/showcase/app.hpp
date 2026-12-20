#pragma once
#include "macui/glass.hpp"
#include <imgui.h>
#include <string>
struct App {
  std::string sample, output, page, sidebarMode, appearance;
  int limit = 0, frame = 0;
  double gpu = -1;
  std::string device;
  void draw();
};
void photograph(ImDrawList *, ImVec2, ImVec2, bool fixture);
void releasePhoto();
void submitGlass(const ImDrawList *, const ImDrawCmd *);
