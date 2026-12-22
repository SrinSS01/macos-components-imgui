#include <macui/window.hpp>
#include <macui/selection.hpp>
#include <cmath>
#include <cstdio>

using namespace MacUI;
#define CHECK(expr)                                                                            \
  do {                                                                                         \
    if (!(expr)) {                                                                             \
      std::fprintf(stderr, "line %d: %s failed\n", __LINE__, #expr);                           \
      return 1;                                                                                \
    }                                                                                          \
  } while (false)

namespace {
void capture(const ImDrawList *, const ImDrawCmd *) {}
int run() {
  auto &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.DisplaySize = {900, 600};
  io.DisplayFramebufferScale = {2, 2};
  io.Fonts->AddFontDefault();
  io.Fonts->Build();
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  Context ui;
  ImVec2 pos{90, 70}, start{}, cursor{}, clipMin{}, clipMax{}, afterRow{};
  Rect sub{}, flow{}, local{}, nav{}, last{};
  ImGuiID rootID{}, childID{};
  bool on = false;
  int clicked = 0;
  float value = .5f, scrollY = 0;
  Glass plate;
  auto frame = [&] {
    ImGui::NewFrame();
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize({410, 360});
    ImGui::Begin("Host", nullptr, ImGuiWindowFlags_NoTitleBar);
    ImGui::Dummy({70, 12});
    ui.beginInWindow();
    ui.button("repeat", "Root");
    rootID = ImGui::GetItemID();
    ui.end();
    ImGui::SetNextWindowScroll({0, scrollY});
    ImGui::BeginChild("embedded", {320, 210});
    start = ImGui::GetCursorScreenPos();
    clipMin = ImGui::GetWindowDrawList()->GetClipRectMin();
    clipMax = ImGui::GetWindowDrawList()->GetClipRectMax();
    ui.beginInWindow(capture);
    nav = ui.next(73, 36);
    navigation(ui, "nav", nav, true, false);
    ImGui::SameLine(0, 12);
    if (ui.button("repeat", "Child"))
      ++clicked;
    childID = ImGui::GetItemID();
    afterRow = ImGui::GetCursorScreenPos();
    ui.toggle("sound", on);
    ImGui::SetNextItemWidth(175);
    slider(ui, "volume", value);
    auto available = ImGui::GetContentRegionAvail().x;
    flow = ui.next(-9, 32);
    sub = flow.relative({10, 4, 60, 24});
    ui.button("nested", sub, "Nested");
    cursor = ImGui::GetCursorScreenPos();
    local = ui.local({15, 150, 110, 24});
    if (ui.button("local", local, "Local"))
      ++clicked;
    // Fixed placement should leave the flow cursor alone.
    last = ui.next(0, 180);
    ui.end();
    bool parentIntact = ImGui::GetWindowDrawList()->GetClipRectMin().x == clipMin.x;
    ImGui::EndChild();
    ImGui::End();
    ImGui::Render();
    plate = {};
    for (auto *list : ImGui::GetDrawData()->CmdLists)
      for (auto &cmd : list->CmdBuffer)
        if (cmd.UserCallback == capture)
          plate = *static_cast<const Glass *>(cmd.UserCallbackData);
    return parentIntact && flow.w == available - 9 && last.w == available;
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
  CHECK(frame());
  CHECK(rootID && childID && rootID != childID);
  CHECK(ui.semantics.size() == 8);
  CHECK(nav.x == start.x && nav.y == start.y);
  const auto child = ui.semantics[3].bounds;
  CHECK(child.x == nav.max().x + 12 && child.y == nav.y);
  CHECK(afterRow.y == nav.max().y + ImGui::GetStyle().ItemSpacing.y);
  CHECK(ui.semantics[4].bounds.y == afterRow.y);
  CHECK(ui.semantics[5].bounds.w == 175);
  CHECK(sub.x == start.x + 10 && sub.y == flow.y + 4);
  CHECK(cursor.y == flow.max().y + ImGui::GetStyle().ItemSpacing.y);
  CHECK(last.y == cursor.y && local.y == start.y + 150);
  CHECK(plate.x == nav.x * 2 && plate.y == nav.y * 2);
  CHECK(plate.clip.offset.x == int(clipMin.x * 2) && plate.clip.offset.y == int(clipMin.y * 2));
  CHECK(plate.clip.extent.height == unsigned((clipMax.y - clipMin.y) * 2));
  click(child.x + 8, child.y + 8);
  CHECK(clicked == 1);
  click(start.x + 20, afterRow.y + 10);
  CHECK(on);
  auto old = start;
  pos.x += 130;
  pos.y += 65;
  CHECK(frame());
  CHECK(start.x == old.x + 130 && start.y == old.y + 65);
  click(child.x + 8, child.y + 8);
  CHECK(clicked == 1);
  scrollY = 65;
  CHECK(frame());
  CHECK(start.y == old.y && local.y == start.y + 150);
  click(local.x + 20, local.y + 10);
  CHECK(clicked == 2);
  click(start.x + 100, start.y + 10);
  CHECK(clicked == 2); // child button scrolled beyond the clip
  return 0;
}
} // namespace
int main() {
  ImGui::CreateContext();
  const int result = run();
  ImGui::DestroyContext();
  return result;
}
