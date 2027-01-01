#include <macui/sidebar.hpp>
#include <cmath>
#include <cstdio>
#include <string>

using namespace MacUI;
#define CHECK(x)                                                                               \
  do {                                                                                         \
    if (!(x)) {                                                                                \
      std::fprintf(stderr, "line %d: %s failed\n", __LINE__, #x);                              \
      return 1;                                                                                \
    }                                                                                          \
  } while (false)
static Glass captured;
static void capture(const ImDrawList *, const ImDrawCmd *) {}
int main(int argc, char **argv) {
  ImGui::CreateContext();
  auto &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.DisplaySize = {1140, 764};
  io.DeltaTime = 1.f / 60;
  io.Fonts->AddFontDefault();
  io.Fonts->Build();
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  Context u;
  Sidebar nav;
  const auto secondMod = io.ConfigMacOSXBehaviors ? ImGuiMod_Super : ImGuiMod_Alt;
  nav.shortcut = ImGuiMod_Ctrl | secondMod | ImGuiKey_S;
  nav.minimum = 200;
  nav.maximum = 300;
  nav.minimumDetail = 730;
  SidebarLayout layout{};
  int renders = 0, clicks = 0;
  double clock = 0;
  auto draw = [&](double dt = 1. / 60) {
    ImGui::NewFrame();
    u.begin(clock += dt, capture);
    layout = nav.layout(u, "nav", {0, 0, io.DisplaySize.x, io.DisplaySize.y});
    nav.draw(
        u, "nav", layout,
        [&](Rect p) {
          renders++;
          if (sidebarItem(u, "page", {p.x + 10, p.y + 44, p.w - 20, 24}, "Page", true))
            clicks++;
        },
        28);
    u.end();
    ImGui::Render();
    captured = {};
    for (auto *list : ImGui::GetDrawData()->CmdLists)
      for (const auto &cmd : list->CmdBuffer)
        if (cmd.UserCallback == capture)
          captured = *static_cast<const Glass *>(cmd.UserCallbackData);
  };
  auto move = [&](float x, float y) {
    io.AddMousePosEvent(x, y);
    draw();
  };
  auto mouse = [&](bool down) {
    io.AddMouseButtonEvent(0, down);
    draw();
  };
  auto click = [&](float x, float y) {
    move(x, y);
    mouse(true);
    mouse(false);
  };
  auto shortcut = [&] {
    io.AddKeyEvent(ImGuiMod_Ctrl, true);
    io.AddKeyEvent(secondMod, true);
    io.AddKeyEvent(ImGuiKey_S, true);
    draw();
    io.AddKeyEvent(ImGuiKey_S, false);
    io.AddKeyEvent(ImGuiMod_Ctrl, false);
    io.AddKeyEvent(secondMod, false);
    draw();
  };
  draw();
  if (argc == 2 && std::string(argv[1]) == "--trace") {
    for (int fps : {30, 60, 120, 0}) {
      for (bool show : {false, true}) {
        nav.expanded = show;
        constexpr int cadence[] = {30, 120, 75, 60, 90};
        double t = 0;
        for (int i = 0; t < .51; i++) {
          double dt = i ? 1. / (fps ? fps : cadence[(i - 1) % 5]) : 0.;
          t += dt;
          draw(dt);
          std::printf("%d,%s,%.9f,%.0f\n", fps, show ? "expand" : "collapse", t,
                      layout.detail.x);
        }
      }
    }
    ImGui::DestroyContext();
    return 0;
  }
  CHECK(layout.detail.x == 226 && layout.detail.w == 914);
  CHECK(captured.sidebar && captured.x == 8 && captured.w == 218 && captured.h == 748);
  CHECK(captured.mirrorX == 254);
  click(85, 65);
  CHECK(clicks == 1);
  click(196, 39);
  CHECK(!nav.expanded);
  draw(.11);
  CHECK(layout.detail.x > 0 && layout.detail.x < 226);
  auto old = layout.fraction;
  nav.expanded = true;
  draw(0);
  CHECK(std::abs(old - layout.fraction) < .0001);
  draw(.35);
  CHECK(layout.detail.x == 226);
  shortcut();
  CHECK(!nav.expanded);
  draw(.4);
  CHECK(layout.detail.x == 0 && layout.detail.w == 1140);
  CHECK(!captured.sidebar && layout.toggle.x >= 0);
  CHECK(captured.capsule && captured.lens == 18);
  int before = renders;
  click(85, 65);
  CHECK(clicks == 1 && renders == before);
  click(32, 39);
  CHECK(nav.expanded);
  draw(.35);
  move(226, 310);
  mouse(true);
  move(276, 310);
  mouse(false);
  CHECK(nav.width == 276 && layout.detail.x == 276);
  io.DisplaySize.x = 960;
  draw();
  CHECK(layout.detail.x == 230 && nav.width == 276);
  io.DisplaySize.x = 1140;
  draw();
  CHECK(layout.detail.x == 276);
  u.theme.reduceMotion = true;
  click(246, 39);
  CHECK(layout.fraction == 0);
  click(32, 39);
  CHECK(layout.fraction == 1 && layout.detail.x == 276);
  u.theme.opaque = true;
  draw();
  CHECK(captured.opaque && captured.mirrorX == 0);
  u.theme.opaque = false;
  // A disabled pane ignores the application shortcut.
  u.disabled = true;
  shortcut();
  CHECK(nav.expanded);
  u.disabled = false;
  io.DisplayFramebufferScale = {2, 2};
  draw();
  CHECK(captured.mirrorX == 608 && captured.x == 16 && captured.w == 536);
  // Compact showcase header. The hover target should be equally inset
  // from both rims, without the floating plate until collapse.
  nav.toggleOrigin = {102, 13};
  for (float width : {200.f, 226.f, 300.f}) {
    nav.width = width;
    draw();
    CHECK(layout.toggle.y - layout.pane.y == 5);
    CHECK(layout.pane.max().x - layout.toggle.max().x == 5);
    CHECK(captured.sidebar);
  }
  click(layout.toggle.max().x - 2, 27);
  CHECK(!nav.expanded && layout.toggle.x == 102 && captured.capsule);
  // Overlay spans the host. It must never reserve space in the detail.
  nav.trailingOverlay = true;
  nav.expanded = true;
  nav.width = 280;
  draw();
  CHECK(layout.detail.x == 0 && layout.detail.w == 1140 && layout.pane.x == 860);
  CHECK(layout.pane.y == 0 && layout.pane.h == 764 && layout.toggle.w == 0);
  CHECK(captured.trailingSidebar && captured.sidebar && captured.mirrorX == 1720);
  CHECK(captured.w == 560 && captured.h == 1528);
  u.theme.opaque = true;
  draw();
  CHECK(captured.opaque && !captured.mirrorX);
  u.theme.reduceMotion = false;
  nav.expanded = false;
  draw();
  draw(.12);
  CHECK(layout.pane.x > 860 && layout.pane.x < 1140 && layout.detail.w == 1140);
  draw(.3);
  CHECK(layout.pane.x == 1140 && !captured.sidebar);
  ImGui::DestroyContext();
}
