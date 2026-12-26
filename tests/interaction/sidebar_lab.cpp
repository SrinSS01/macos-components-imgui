#include <macui/sidebar.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace MacUI;
void sidebarLab(Context &, Rect, const SidebarLayout &);
// The photograph has an SDL/Vulkan lifetime. Only the gallery and swatches
// are needed to drive the real ImGui input path in this headless test.
void photograph(ImDrawList *, ImVec2, ImVec2, bool) {}
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Line %d: %s failed\n", \
                                          __LINE__, #expr); return 1; } } while (false)

int main() {
  ImGui::CreateContext();
  auto &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.DisplaySize = {1140, 764};
  io.Fonts->AddFontDefault();
  io.Fonts->AddFontDefault();
  io.Fonts->Build();
  Context ui;
  Sidebar nav;
  double time = 0;
  auto frame = [&] {
    ImGui::NewFrame();
    ui.begin(time += 1. / 60);
    auto layout = nav.layout(ui, "navigation", {0, 0, 1140, 764});
    sidebarLab(ui, {254, 79, 858, 633}, layout);
    nav.draw(ui, "navigation", layout, [](Rect) {}, 28);
    ui.end();
    ImGui::Render();
  };
  auto find = [&](const char *name) {
    for (const auto &e : ui.semantics)
      if (e.name == name)
        return e;
    return Element{};
  };
  auto position = [&] { return std::stoi(find("Distance from sidebar").value); };
  auto click = [&](const char *name) {
    auto r = find(name).bounds;
    io.AddMousePosEvent(r.x + r.w / 2, r.y + r.h / 2);
    frame();
    io.AddMouseButtonEvent(0, true);
    frame();
    io.AddMouseButtonEvent(0, false);
    frame();
    frame();
  };
  frame();
  click("Red");
  click("Underneath");
  CHECK(position() == 7);
  io.AddMousePosEvent(600, 310);
  frame();
  io.AddMouseWheelEvent(0, 1);
  frame();
  CHECK(position() > 7);
  io.AddMouseWheelEvent(1, 0);
  frame();
  CHECK(position() == 7);
  io.AddMouseButtonEvent(0, true);
  frame();
  io.AddMousePosEvent(776, 310);
  frame();
  io.AddMouseButtonEvent(0, false);
  frame();
  CHECK(position() == 46);
  click("Near");
  CHECK(position() == 53);
  click("Play");
  CHECK(find("Pause").bounds.w > 0);
  for (int i = 0; i < 60; ++i)
    frame();
  CHECK(position() < 46);
  click("Reset");
  CHECK(position() == 53 && find("Play").bounds.w > 0);
  ImGui::DestroyContext();
}
