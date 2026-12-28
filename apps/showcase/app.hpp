#pragma once
#include "macui/window.hpp"
#include <imgui.h>
#include <string>
#include <vector>
namespace MacUI {
struct Context;
struct Rect;
} // namespace MacUI
struct App {
  std::string videoPath, playerReference;
  bool expanded = false;
  bool nativeWindow = false, maximized = false, windowDark = false;
  MacUI::WindowAction windowAction{};
  static constexpr float dragHeight = 46;
  std::vector<MacUI::Rect> dragExclusions;
  void playerPage(MacUI::Context &, MacUI::Rect);
  void suspendPlayer();
  void pollVideo();
  std::string sample, output, page, sidebarMode, appearance, hold;
  bool sidebarProbe = false;
  int edgeOffset = -1;
  int sidebarGap = 0, sidebarScroll = 0;
  bool sidebarNeutral = false;
  ImVec2 holdPoint{};
  std::vector<std::string> clicks;
  static constexpr int clickFrames = 5;
  int limit = 0, frame = 0;
  double gpu = -1;
  std::string graphicsAPI = "Vulkan", device;
  // Input and bound values for reproducible thumb capture jobs.
  bool switchProbe() const { return sample == "tracking/dark/green4x/toggle"; }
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
void releasePlayer();
ImTextureID videoTexture(const unsigned char *, int, int);
void submitGlass(const ImDrawList *, const ImDrawCmd *);
