#pragma once
#include "macui/glass.hpp"
#include <imgui.h>
#include <string>
#include <vector>
struct App {
  std::string sample, output, page, sidebarMode, appearance, hold;
  ImVec2 holdPoint{};
  std::vector<std::string> clicks;
  static constexpr int clickFrames = 5;
  int limit = 0, frame = 0;
  double gpu = -1;
  std::string device;
  // Input and bound values for reproducible thumb capture jobs.
  bool tracking() const {
    return sample.starts_with("tracking/") || sample.starts_with("click/");
  }
  bool switchValue = false;
  float sliderValue = .5f;
  ImVec2 trackingInput(ImGuiIO &);
  void draw();
};
void photograph(ImDrawList *, ImVec2, ImVec2, bool fixture);
void releasePhoto();
void submitGlass(const ImDrawList *, const ImDrawCmd *);
