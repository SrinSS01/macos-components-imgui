#include <macui/window.hpp>
#include <cstdio>

using namespace MacUI;
#define CHECK(expr)                                                                            \
  do {                                                                                         \
    if (!(expr)) {                                                                             \
      std::fprintf(stderr, "Line %d: %s failed\n", __LINE__, #expr);                           \
      return 1;                                                                                \
    }                                                                                          \
  } while (false)

namespace {
void capture(const ImDrawList *, const ImDrawCmd *) {}

int run() {
  auto &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.DisplaySize = {640, 400};
  io.DisplayFramebufferScale = {2, 2};
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  io.Fonts->AddFontDefault();
  io.Fonts->Build();

  Context u;
  bool back = true, forward = false, focus = false, files = false;
  FileSelection selection;
  FileItem folder{"a", "", "A", "Folder", true};
  Glass glass;
  auto frame = [&]() {
    ImGui::NewFrame();
    u.begin(ImGui::GetTime(), capture);
    auto result = NavigationAction::None;
    if (files) {
      fileChooser(u, "files", {80, 88, 480, 260}, selection, {&folder, 1}, {});
    } else {
      if (focus) {
        ImGui::SetKeyboardFocusHere();
        ImGui::SetNavCursorVisible(true);
      }
      result = navigation(u, "navigation", {80, 88, 73, 36}, back, forward);
    }
    u.end();
    ImGui::Render();
    glass = {};
    for (auto *list : ImGui::GetDrawData()->CmdLists)
      for (auto &cmd : list->CmdBuffer)
        if (cmd.UserCallback == capture)
          glass = *static_cast<const Glass *>(cmd.UserCallbackData);
    return result;
  };
  auto click = [&](float x) {
    io.AddMousePosEvent(x, 106);
    frame();
    io.AddMouseButtonEvent(0, true);
    frame();
    io.AddMouseButtonEvent(0, false);
    return frame();
  };

  frame();
  CHECK(glass.capsule && glass.x == 160 && glass.y == 176 && glass.w == 146 && glass.h == 72);
  CHECK(u.semantics.size() == 2);
  CHECK(u.semantics[0].name == "Back" && !u.semantics[0].disabled);
  CHECK(u.semantics[1].name == "Forward" && u.semantics[1].disabled);
  CHECK(click(98) == NavigationAction::Back);
  CHECK(click(134) == NavigationAction::None);
  CHECK(!u.disabled);
  back = false;
  forward = true;
  u.theme.dark = true;
  CHECK(click(98) == NavigationAction::None);
  CHECK(click(134) == NavigationAction::Forward);
  CHECK(glass.dark);
  back = true;
  u.disabled = true;
  CHECK(click(98) == NavigationAction::None && u.disabled);
  CHECK(click(134) == NavigationAction::None && u.disabled);
  u.disabled = false;
  u.theme.opaque = true;
  CHECK(click(134) == NavigationAction::Forward && glass.w == 0);
  focus = true;
  frame();
  focus = false;
  frame();
  CHECK(u.semantics[0].focused);
  io.AddKeyEvent(ImGuiKey_Space, true);
  CHECK(frame() == NavigationAction::Back);
  io.AddKeyEvent(ImGuiKey_Space, false);
  frame();

  files = true;
  selection.directory = "a";
  selection.back.push_back("");
  click(108);
  CHECK(selection.directory.empty() && selection.back.empty() && selection.forward.size() == 1);
  click(135);
  CHECK(selection.directory == "a" && selection.forward.empty() && selection.back.size() == 1);

  // Traffic light colors, group hover glyphs, press darkening and actions.
  Window win{{10, 12, 360, 220}};
  u.theme = {};
  u.disabled = false;
  auto hasColor = [](Color target) {
    for (auto *list : ImGui::GetDrawData()->CmdLists)
      for (const auto &v : list->VtxBuffer)
        if (v.col == target)
          return true;
    return false;
  };
  auto winFrame = [&]() {
    ImGui::NewFrame();
    u.begin(ImGui::GetTime(), capture);
    auto out = window(u, "win", {0, 0, 500, 360}, win, "Document", true);
    u.end();
    ImGui::Render();
    return out;
  };
  io.AddMousePosEvent(300, 300);
  winFrame();
  CHECK(hasColor(rgb(0xff5c5f)) && hasColor(rgb(0xfac800)) && hasColor(rgb(0x34c759)));
  CHECK(!hasColor(rgb(0x8b2e30)) && !hasColor(rgb(0x886c00)) && !hasColor(rgb(0x186c2d)));

  // Hovering one button lights all three active fills and opaque symbols, even when inactive.
  u.theme.active = false;
  io.AddMousePosEvent(36, 38); // Close center is (10 + 26, 12 + 26) = (36, 38)
  winFrame();
  CHECK(hasColor(rgb(0xff5c5f)) && hasColor(rgb(0xfac800)) && hasColor(rgb(0x34c759)));
  CHECK(hasColor(rgb(0x8b2e30)) && hasColor(rgb(0x886c00)) && hasColor(rgb(0x186c2d)));

  // Holding Close darkens its circle and opaque symbol without affecting sibling fills.
  io.AddMouseButtonEvent(0, true);
  winFrame();
  CHECK(!hasColor(rgb(0xff5c5f)) && hasColor(rgb(0xfac800)) && hasColor(rgb(0x34c759)));
  CHECK(!hasColor(rgb(0x8b2e30)) && hasColor(rgb(0x886c00)) && hasColor(rgb(0x186c2d)));
  io.AddMousePosEvent(300, 300); // release outside cancels Close
  io.AddMouseButtonEvent(0, false);
  CHECK(winFrame().action == WindowAction::None && win.visible);

  // Inactive + Increase contrast draws neutral opaque symbols without hover.
  u.theme.contrast = true;
  u.theme.dark = true;
  winFrame();
  CHECK(hasColor(rgb(0x414141)) && hasColor(rgb(0xaaaaae)));
  u.theme.contrast = false;
  u.theme.active = true;

  // Zoom -> Restore -> Minimize -> Close.
  auto winClick = [&](float x, float y) {
    io.AddMousePosEvent(x, y);
    winFrame();
    io.AddMouseButtonEvent(0, true);
    winFrame();
    io.AddMouseButtonEvent(0, false);
    return winFrame();
  };
  CHECK(winClick(82, 38).action == WindowAction::Zoom && win.zoomed);
  // In zoomed mode, Restore center is at (0 + 26 + 46, 0 + 26) = (72, 26).
  CHECK(winClick(72, 26).action == WindowAction::Restore && !win.zoomed);
  CHECK(winClick(59, 38).action == WindowAction::Minimize && win.minimized);
  win.minimized = false;
  CHECK(winClick(36, 38).action == WindowAction::Close && !win.visible);
  auto lights = [&](bool interactive, bool zoomed) {
    ImGui::NewFrame();
    u.begin(ImGui::GetTime(), capture);
    auto action = trafficLights(u, "host", {27, 27}, zoomed, interactive);
    u.end();
    ImGui::Render();
    return action;
  };
  for (int i = 0; i < 4; ++i) {
    constexpr WindowAction expected[] = {WindowAction::Close, WindowAction::Minimize,
                                         WindowAction::Zoom, WindowAction::Restore};
    io.AddMousePosEvent(27.f + 23 * (i == 3 ? 2 : i), 27);
    for (bool interactive : {false, true}) {
      lights(interactive, i == 3);
      CHECK(u.semantics.size() == (interactive ? 3 : 0));
      io.AddMouseButtonEvent(0, true);
      CHECK(lights(interactive, i == 3) == WindowAction::None);
      io.AddMouseButtonEvent(0, false);
      CHECK(lights(interactive, i == 3) == (interactive ? expected[i] : WindowAction::None));
    }
  }
  return 0;
}
} // namespace
int main() {
  ImGui::CreateContext();
  const int result = run();
  ImGui::DestroyContext();
  return result;
}
