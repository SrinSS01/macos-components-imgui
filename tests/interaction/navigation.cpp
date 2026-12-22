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
  return 0;
}
} // namespace
int main() {
  ImGui::CreateContext();
  const int result = run();
  ImGui::DestroyContext();
  return result;
}
