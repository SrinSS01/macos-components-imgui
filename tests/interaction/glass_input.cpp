#include <macui/ui.hpp>
#include <cstdio>
using namespace MacUI;
static void callback(const ImDrawList *, const ImDrawCmd *) {}
#define CHECK(cond)                                                                            \
  do {                                                                                         \
    if (!(cond)) {                                                                             \
      std::fprintf(stderr, "Line %d failed: %s\n", __LINE__, #cond);                           \
      return 1;                                                                                \
    }                                                                                          \
  } while (false)
int main() {
  ImGui::CreateContext();
  auto &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.DisplaySize = {500, 300};
  io.DisplayFramebufferScale = {2, 2};
  io.Fonts->AddFontDefault();
  io.Fonts->Build();
  Context u;
  bool open = true;
  int below = 0, above = 0, middle = 0;
  bool raw = false, newRow = false;
  ImDrawCallback shader = callback;
  auto frame = [&] {
    ImGui::NewFrame();
    u.begin(ImGui::GetTime(), shader);
    raw = u.pointerAvailable("raw");
    below += u.hit(newRow ? "new row" : "below", {5, 5, 480, 280}).clicked;
    if (open) {
      u.draw->PushClipRect({40, 30}, {260, 220}, true);
      Glass g{20, 40, 120, 120, 30};
      g.x2 = 160;
      g.y2 = 40;
      g.w2 = 120;
      g.h2 = 120;
      g.radius2 = 30;
      g.merge = 52;
      u.glass(g);
      u.draw->PopClipRect();
      middle += u.hit("middle", {50, 70, 74, 40}).clicked;
      Glass top{90, 80, 46, 48, 10};
      top.arrow = {113, 113, 10, 16};
      u.glass(top);
      above += u.hit("above", {100, 90, 26, 20}).clicked;
      u.glass({320, 40, 100, 100, 50});
    }
    u.end();
    ImGui::Render();
  };
  auto click = [&](float x, float y) {
    io.AddMousePosEvent(x, y);
    frame();
    io.AddMouseButtonEvent(0, true);
    frame();
    io.AddMouseButtonEvent(0, false);
    frame();
  };
  frame();
  frame();
  newRow = true;
  io.AddMousePosEvent(72, 130);
  frame();
  CHECK(!raw);
  click(72, 130);
  CHECK(!raw && below == 0);
  click(65, 90);
  CHECK(middle == 1 && below == 0);
  click(110, 100);
  CHECK(above == 1 && middle == 1 && below == 0);
  click(112, 74);
  CHECK(middle == 1 && !raw); // arrow above the middle button
  click(220, 101);
  CHECK(!raw && below == 0);
  click(150, 100);
  CHECK(!raw && below == 0); // neck of smooth union
  click(265, 100);
  CHECK(raw && below == 1); // outside the draw clip
  click(321, 41);
  CHECK(raw && below == 2); // transparent corner
  click(370, 75);
  CHECK(!raw && below == 2);
  io.AddMousePosEvent(305, 75);
  frame();
  io.AddMouseButtonEvent(0, true);
  frame();
  io.AddMousePosEvent(370, 75);
  frame();
  io.AddMouseButtonEvent(0, false);
  frame();
  CHECK(below == 2);
  shader = nullptr;
  frame();
  click(370, 75);
  CHECK(!raw && below == 2);
  click(110, 100);
  CHECK(above == 2 && below == 2);
  open = false;
  frame();
  click(110, 100);
  CHECK(raw && below == 3);
  ImGui::DestroyContext();
}
