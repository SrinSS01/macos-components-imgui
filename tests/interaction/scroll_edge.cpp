#include <macui/views.hpp>
#include <cstdio>

using namespace MacUI;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Line %d: %s failed\n", \
                                          __LINE__, #expr); return 1; } } while (false)

static void capture(const ImDrawList *, const ImDrawCmd *) {}

int main() {
  ImGui::CreateContext();
  auto &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.DisplaySize = {600, 400};
  io.DisplayFramebufferScale = {2, 2};
  io.Fonts->AddFontDefault();
  io.Fonts->Build();
  Context ui;
  ui.theme.reduceMotion = true;
  ScrollState state;
  HeaderMode mode = HeaderMode::Blur;
  Rect viewport{120, 40, 400, 250}, header{};
  int coveredClicks = 0, toolbarClicks = 0, passes = 0;
  bool glassAvailable = true;
  Glass effect{}, toolbar{};
  int overflowClicks = 0;
  bool drawPlate = false;
  ScrollFooter footer;
  int footerClicks = 0;
  float clipBottom = 0;
  float clipTop = 0;
  auto frame = [&] {
    ImGui::NewFrame();
    ui.begin(ImGui::GetTime(), glassAvailable ? capture : nullptr);
    header = {};
    auto foreground = [&](Rect bar) {
      header = bar;
      if (drawPlate) {
        ui.glass({bar.x + 100, bar.y + 4, 72, 32, 16});
        overflowClicks += ui.hit("outside", bar.relative({100, 40, 72, 16}), "button").clicked;
      }
      toolbarClicks += ui.hit("action", bar.relative({20, 8, 66, 24}), "button").clicked;
      ui.fill(bar.relative({20, 8, 66, 24}), rgb(0xff0000));
    };
    scroll(ui, "page", viewport, 600, state, [&](float offset) {
      clipTop = ui.draw->GetClipRectMin().y;
      clipBottom = ui.draw->GetClipRectMax().y;
      auto row = viewport.relative({20, 48 - offset, 66, 24});
      coveredClicks += ui.hit("row", row, "button").clicked;
      ui.fill(row, rgb(0x123456));
      if (footer.height)
        coveredClicks += ui.hit("under", {140, 250, 66, 24}, "button").clicked;
    }, ScrollHeader{40, mode, rgb(0x334455), foreground, footer.height > 0}, footer);
    ui.end();
    ImGui::Render();
    toolbar = {};
    passes = 0;
    for (auto *list : ImGui::GetDrawData()->CmdLists)
      for (const auto &cmd : list->CmdBuffer)
        if (cmd.UserCallback == capture) {
          auto &glass = *static_cast<const Glass *>(cmd.UserCallbackData);
          if (glass.scrollEdge) {
            ++passes;
            effect = glass;
          } else {
            toolbar = glass;
          }
        }
  };
  auto click = [&] {
    io.AddMouseButtonEvent(0, true);
    frame();
    io.AddMouseButtonEvent(0, false);
    frame();
  };
  io.AddMousePosEvent(155, 60);
  frame();
  CHECK(!passes && header.y == 40);
  io.AddMouseWheelEvent(0, -1);
  frame();
  CHECK(state.y == 32 && header.y == 40 && header.h == 40 && clipTop == 40);
  CHECK(passes == 1 && effect.scrollEdge && effect.scale == 2);
  CHECK(effect.x == 240 && effect.y == 80 && effect.w == 800 && effect.h == 136);
  CHECK(effect.clip.offset.x == 240 && effect.clip.offset.y == 80 &&
        effect.clip.extent.width == 800 && effect.clip.extent.height == 136);
  click();
  CHECK(toolbarClicks == 1 && coveredClicks == 0);
  mode = HeaderMode::Opaque;
  frame();
  CHECK(!passes && state.y == 32 && header.y == 40 && clipTop == 80);
  click();
  CHECK(toolbarClicks == 2 && coveredClicks == 0);
  mode = HeaderMode::ScrollWithContent;
  frame();
  CHECK(header.y == 8 && clipTop == 40 && !passes && state.y == 32);
  click();
  CHECK(toolbarClicks == 2 && coveredClicks == 1);
  state.y = 42;
  frame();
  CHECK(!passes && header.h == 0);
  mode = HeaderMode::Blur;
  ui.theme.opaque = true;
  frame();
  CHECK(!passes && clipTop == 80 && header.y == 40);
  ui.theme.opaque = false;
  ui.theme.contrast = true;
  frame();
  CHECK(!passes && clipTop == 80);
  ui.theme.contrast = false;
  glassAvailable = false;
  frame();
  CHECK(!passes && clipTop == 80);
  glassAvailable = true;
  // A floating control casts a shadow past the header's lower edge. The
  // pane still clips the shadow and the toolbar hit area still ends at y=80.
  drawPlate = true;
  io.AddMousePosEvent(245, 86);
  frame();
  CHECK(toolbar.clip.offset.y == 80 && toolbar.clip.extent.height == 500);
  click();
  CHECK(overflowClicks == 0);
  mode = HeaderMode::Opaque;
  frame();
  CHECK(toolbar.clip.offset.y == 80 && toolbar.clip.extent.height == 80);
  mode = HeaderMode::Blur;
  drawPlate = false;
  viewport.h = 36;
  state.y = 900;
  frame();
  CHECK(header.h == 36 && effect.clip.extent.height == 72 && state.y == 564);
  viewport.h = 700;
  frame();
  CHECK(state.y == 0 && !passes);
  viewport.h = 250;
  footer = {48, [&](Rect bar) {
    footerClicks += ui.hit("pinned", bar.relative({20, 8, 66, 24}), "button").clicked;
  }};
  io.AddMousePosEvent(155, 260);
  frame();
  CHECK(passes == 1 && effect.sidebar && effect.bottomEdge && clipBottom == 290);
  CHECK(effect.y == 428 && effect.h == 152 && effect.clip.extent.height == 152);
  click();
  CHECK(footerClicks == 1 && coveredClicks == 1);
  state.y = 60;
  frame();
  CHECK(passes == 2 && effect.bottomEdge);
  ui.theme.opaque = true;
  frame();
  CHECK(!passes && clipTop == 80 && clipBottom == 242);
  ui.theme.opaque = false;
  state.y = 350;
  frame();
  CHECK(passes == 1 && !effect.bottomEdge && effect.sidebar);
  viewport.h = 700;
  frame();
  CHECK(!passes && state.y == 0);
  ImGui::DestroyContext();
}
