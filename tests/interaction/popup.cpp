// Real pointer events exercise both popup placement and hit testing.
#include <macui/window.hpp>
#include <macui/pickers.hpp>
#include "../../src/components/popup.hpp"
#include <cstdio>

using namespace MacUI;
#define CHECK(test)                                                                            \
  do {                                                                                         \
    if (!(test)) {                                                                             \
      std::fprintf(stderr, "Line %d: %s failed\n", __LINE__, #test);                           \
      return 1;                                                                                \
    }                                                                                          \
  } while (false)

namespace {
bool contains(Rect a, Rect b) {
  return b.x >= a.x && b.y >= a.y && b.max().x <= a.max().x && b.max().y <= a.max().y;
}
void discard(const ImDrawList *, const ImDrawCmd *) {}
int run() {
  // Exercise nonzero work origins and the bounds including the arrow.
  const Rect area{51, 65, 432, 255};
  for (float x : {51.f, 230.f, 482.f})
    for (float y : {65.f, 190.f, 319.f})
      for (auto size : {ImVec2(160, 64), ImVec2(700, 600)}) {
        Rect a{x, y, 1, 1};
        CHECK(contains(area, detail::dropdown(area, a, size)));
        CHECK(contains(area, detail::atPointer(area, a.min(), size)));
        CHECK(contains(area, detail::beside(area, a, size)));
        auto b = detail::bubble(area, a, size);
        CHECK(contains(area, b.body));
        CHECK(b.tip >= area.x && b.tip <= area.max().x);
        CHECK(b.base - b.halfWidth >= b.body.x && b.base + b.halfWidth <= b.body.max().x);
        CHECK(b.above ? b.body.max().y + b.depth <= area.max().y
                      : b.body.y - b.depth >= area.y);
        if (y == 319)
          CHECK(b.above);
        if (y == 65)
          CHECK(!b.above);
      }
  CHECK(detail::beside(area, {420, 100, 40, 20}, {180, 80}).x == 240);
  CHECK(detail::beside(area, {60, 100, 40, 20}, {180, 80}, true).x == 100);
  CHECK(detail::dropdown(area, {70, 300, 55, 20}, {120, 80}).y == 216);
  CHECK(detail::dropdown(area, {70, 70, 55, 20}, {120, 80}).y == 94);
  auto &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  io.DisplaySize = {640, 380};
  io.DisplayFramebufferScale = {2, 2};
  io.DeltaTime = 1.f / 60;
  io.Fonts->AddFontDefault();
  io.Fonts->Build();
  Context ui;
  Rect trigger{530, 340, 100, 24};
  int choice = 0, result = 0;
  std::string comboValue;
  std::vector<std::string> choices{"One", "Two", "Three", "Four", "Five", "Six"};
  std::vector<Command> items{{"Open", "", 1},
                             {"Export", "", 0, false, false, {{"PNG", "", 2}, {"PDF", "", 3}}}};
  std::vector<Menu> menus{{"File", items}};
  enum Mode { Options, Commands, ContextMenu, MenuBar, Combo, Popover } mode = Options;
  std::vector<Glass> surfaces;
  bool renderer = true;
  auto frame = [&]() {
    ImGui::NewFrame();
    ui.begin(ui.time + io.DeltaTime, renderer ? discard : nullptr);
    if (mode == Options)
      ui.menu("options", trigger, choices, choice);
    if (mode == Commands || mode == ContextMenu) {
      int action = commands(ui, "Actions", trigger, items, mode == ContextMenu);
      if (action)
        result = action;
    }
    if (mode == MenuBar)
      menuBar(ui, "bar", trigger, menus);
    if (mode == Combo)
      combo(ui, "combo", trigger, comboValue, choices);
    if (mode == Popover)
      ui.popover(trigger, {160, 64}, "Details");
    ui.end();
    ImGui::Render();
    surfaces.clear();
    for (auto *list : ImGui::GetDrawData()->CmdLists)
      for (const auto &cmd : list->CmdBuffer)
        if (cmd.UserCallback == discard)
          surfaces.push_back(*static_cast<const Glass *>(cmd.UserCallbackData));
  };
  auto click = [&](float x, float y, int mouse = 0) {
    io.AddMousePosEvent(x, y);
    frame();
    io.AddMouseButtonEvent(mouse, true);
    frame();
    io.AddMouseButtonEvent(mouse, false);
    frame();
    frame();
  };
  auto close = [&]() {
    io.AddKeyEvent(ImGuiKey_Escape, true);
    frame();
    io.AddKeyEvent(ImGuiKey_Escape, false);
    frame();
  };
  auto item = [&](const std::string &name) {
    for (const auto &entry : ui.semantics)
      if ((entry.role == "menuitem" || entry.role == "option") && entry.name == name)
        return entry.bounds;
    return Rect{};
  };
  auto visible = [&](const std::string &name) {
    Rect row = item(name);
    return row.w > 0 && contains(detail::popupArea(), row);
  };
  auto choose = [&](const std::string &name) {
    auto r = item(name);
    click(r.x + r.w / 2, r.y + r.h / 2);
  };
  frame();
  click(570, 351);
  CHECK(visible("One") && visible("Six"));
  CHECK(surfaces.size() == 1 && surfaces.front().scale == 2);
  choose("Six");
  CHECK(choice == 5);
  trigger = {5, 5, 100, 24};
  click(32, 16);
  CHECK(visible("One") && visible("Six"));
  close();
  mode = Commands;
  trigger = {530, 340, 100, 24};
  click(570, 351);
  CHECK(visible("Open") && item("Export").max().y < trigger.y);
  choose("Export");
  CHECK(visible("PNG") && item("PNG").max().x < item("Export").x);
  CHECK(surfaces.size() == 2);
  io.DisplaySize = {500, 300};
  trigger = {390, 260, 100, 24};
  frame();
  CHECK(visible("Open") && visible("PDF"));
  choose("PDF");
  CHECK(result == 3);
  mode = ContextMenu;
  click(480, 270, 1);
  CHECK(visible("Open") && item("Open").max().x < 480 && item("Export").max().y < 270);
  choose("Open");
  CHECK(result == 1);
  mode = MenuBar;
  click(416, 270);
  CHECK(visible("Open") && item("Export").max().y < trigger.y);
  close();
  mode = Combo;
  click(478, 270);
  CHECK(visible("One") && visible("Six") && item("Six").max().y < trigger.y);
  CHECK(surfaces.size() == 1);
  choose("Three");
  CHECK(comboValue == "Three");
  mode = Options;
  io.DisplaySize = {160, 145};
  trigger = {48, 110, 99, 24};
  for (int i = 0; i < 30; i++)
    choices.push_back("Item " + std::to_string(i));
  choice = int(choices.size()) - 1;
  click(70, 121);
  CHECK(visible("Item 29"));
  io.AddMousePosEvent(75, 70);
  frame();
  io.AddMouseWheelEvent(0, 100);
  frame();
  frame();
  CHECK(visible("One"));
  choose("One");
  CHECK(choice == 0);
  mode = Popover;
  frame();
  CHECK(!ImGui::GetDrawData()->CmdLists.empty());
  CHECK(surfaces.size() == 1 && surfaces[0].arrow.depth == -24);
  CHECK(surfaces[0].arrow.tip == 195 && surfaces[0].arrow.halfWidth == 26);
  trigger = {30, 15, 75, 20};
  frame();
  CHECK(surfaces.size() == 1 && surfaces[0].arrow.depth == 24);
  ui.theme.opaque = true;
  frame();
  CHECK(surfaces.empty());
  ui.theme.opaque = false;
  renderer = false;
  frame();
  CHECK(surfaces.empty());
  for (auto *list : ImGui::GetDrawData()->CmdLists)
    for (auto &v : list->VtxBuffer)
      CHECK(v.pos.x >= 0 && v.pos.x <= io.DisplaySize.x && v.pos.y >= 0 &&
            v.pos.y <= io.DisplaySize.y);
  return 0;
}
} // namespace
int main() {
  ImGui::CreateContext();
  int result = run();
  ImGui::DestroyContext();
  return result;
}
