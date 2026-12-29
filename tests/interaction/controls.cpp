// Feed ordinary ImGui IO events through public MacUI widgets. These tests
// check dispatch, focus, state and semantic output, not raster equivalence.
#include <algorithm>
#include <cstdio>
#include <limits>
#include <macui/selection.hpp>
#include <macui/tokens.hpp>
#include "../../src/components/thumb.hpp"
#include <macui/views.hpp>
#include <string_view>

using namespace MacUI;
#define VERIFY(expr)                                                                           \
  do {                                                                                         \
    if (!(expr)) {                                                                             \
      std::fprintf(stderr, "Line %d: %s failed\n", __LINE__, #expr);                           \
      return 1;                                                                                \
    }                                                                                          \
  } while (false)

namespace {
void discardGlass(const ImDrawList *, const ImDrawCmd *) {}
struct Harness {
  Context ui;
  Glass thumb, dialogGlass;
  int dialogPasses = 0;
  int changes = 0;
  void settle() {
    for (int i = 0; i < 48; ++i)
      frame();
  }
  ImGuiIO &io = ImGui::GetIO();
  double now = 0;
  int clicks = 0, state = 2, radio = 0, steps = 0, segment = 0, menu = 0, tab = 0, selected = 0,
      folder = -1;
  int command = 0, dialogResponse = 0;
  DialogAction role = DialogAction::Default;
  Presentation presentation = Presentation::Confirmation;
  std::string message = "Confirm changes.", actionLabel = "Save";
  bool paintedAction(Color expected) {
    auto *item = find("button", actionLabel);
    if (!item)
      return false;
    auto box = item->bounds;
    for (auto *list : ImGui::GetDrawData()->CmdLists)
      for (const auto &v : list->VtxBuffer)
        if (v.pos.x >= box.x && v.pos.x <= box.max().x && v.pos.y >= box.y &&
            v.pos.y <= box.max().y && v.col == expected)
          return true;
    return false;
  }
  float volume = .5f, width = 80;
  int row = 0;
  ScrollState listScroll;
  std::vector<Row> list{{"A", ""}, {"B", ""}, {"C", ""}, {"D", ""}, {"E", ""}, {"F", ""}};
  bool on = false, open = false;
  ScrollState scroll;
  std::vector<Row> rows{
      {"Group", "", 0, false}, {"Child", "File", 1, false}, {"Other", "", 0, false}};
  std::vector<Command> actions{{"More", "", 0, false, false, {{"Export", "", 17}}},
                               {"Locked", "", 21, false, true}};

  Harness() {
    io.IniFilename = nullptr;
    io.DisplaySize = {840, 540};
    io.DeltaTime = 1.f / 60;
    io.Fonts->AddFontDefault();
    io.Fonts->Build();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  }
  void frame() {
    ImGui::NewFrame();
    ui.begin(now += io.DeltaTime, discardGlass);
    if (ui.button("continue", {30, 30, 90, 24}, "Continue"))
      ++clicks;
    if (ui.toggle("switch", {30, 70, 54, 24}, on))
      ++changes;
    check(ui, "check", {30, 110, 100, 16}, "Enable", state);
    check(ui, "radio", {30, 150, 100, 16}, "Choice", radio, true);
    slider(ui, "volume", {30, 190, 160, 16}, volume);
    stepper(ui, "steps", {30, 230, 20, 26}, steps);
    segments(ui, "segments", {30, 270, 160, 24}, {"One", "Two", "Three"}, segment);
    ui.menu("format", {30, 330, 126, 24}, {"Original", "PDF", "Text"}, menu);
    tabs(ui, "tabs", {300, 30, 300, 26}, {"General", "Display", "Sound"}, tab);
    table(ui, "outline", {300, 80, 300, 125}, rows, selected, scroll);
    collection(ui, "folders", {300, 220, 300, 100}, {"Desktop", "Documents", "Pictures"},
               folder);
    divider(ui, "resize", {560 + width, 30, 8, 120}, width, 40, 120);
    table(ui, "plain", {620, 220, 204, 110}, list, row, listScroll, true);
    if (auto action = commands(ui, "Actions", {300, 360, 132, 26}, actions))
      command = action;
    if (auto response = dialog(ui, "confirm", open, presentation, "Keep changes?",
                               message, actionLabel, role))
      dialogResponse = response;
    ui.end();
    ImGui::Render();
    thumb = {};
    dialogGlass = {};
    dialogPasses = 0;
    for (auto *list : ImGui::GetDrawData()->CmdLists)
      for (const auto &cmd : list->CmdBuffer)
        if (cmd.UserCallback == discardGlass) {
          auto &g = *static_cast<const Glass *>(cmd.UserCallbackData);
          if (g.thumb != Thumb::None)
            thumb = g;
          if (g.dialog) {
            dialogGlass = g;
            ++dialogPasses;
          }
        }
  }
  void move(float x, float y) {
    io.AddMousePosEvent(x, y);
    frame();
  }
  void mouse(bool down) {
    io.AddMouseButtonEvent(0, down);
    frame();
  }
  void click(float x, float y) {
    move(x, y);
    mouse(true);
    mouse(false);
    frame();
  }
  void key(ImGuiKey k) {
    io.AddKeyEvent(k, true);
    frame();
    io.AddKeyEvent(k, false);
    frame();
  }
  const Element *find(std::string_view role, std::string_view name) {
    auto it = std::find_if(ui.semantics.begin(), ui.semantics.end(),
                           [&](auto &e) { return e.role == role && e.name == name; });
    return it == ui.semantics.end() ? nullptr : &*it;
  }
  bool activate(std::string_view role, std::string_view name) {
    auto e = find(role, name);
    if (!e)
      return false;
    auto r = e->bounds;
    click(r.x + r.w / 2, r.y + r.h / 2);
    return true;
  }
};
int test() {
  Harness h;
  h.frame();
  VERIFY(h.find("checkbox", "Enable") && h.find("checkbox", "Enable")->value == "mixed");
  h.move(55, 40);
  h.mouse(true);
  VERIFY(h.clicks == 0);
  h.move(230, 40);
  h.mouse(false);
  VERIFY(h.clicks == 0); // pointer-up outside cancels
  h.click(55, 40);
  VERIFY(h.clicks == 1);
  h.ui.disabled = true;
  h.frame();
  VERIFY(h.find("button", "Continue") && h.find("button", "Continue")->disabled);
  h.click(55, 40);
  h.click(55, 82);
  h.click(145, 198);
  h.click(40, 235);
  VERIFY(h.clicks == 1 && !h.on && h.volume == .5f && h.steps == 0);
  h.ui.disabled = false;
  h.click(55, 82);
  VERIFY(h.on && h.find("switch", "switch") && h.find("switch", "switch")->value == "on");
  h.click(55, 82);
  VERIFY(!h.on);
  VERIFY(h.changes == 2);
  h.settle();
  VERIFY(h.thumb.thumb == Thumb::None);
  h.move(48, 82);
  h.mouse(true);
  VERIFY(h.thumb.thumb == Thumb::Switch && h.thumb.press > 0 && h.thumb.press < 1);
  h.settle();
  VERIFY(h.thumb.w == 50 && h.thumb.h == 30 && h.thumb.x == 23);
  VERIFY(h.thumb.rail.start == 30 && h.thumb.rail.end == 84 && h.thumb.rail.halfHeight == 12);
  VERIFY(h.thumb.rail.rgb[0] > h.thumb.rail.rgb[1]);
  h.move(56, 82);
  h.settle();
  VERIFY(h.thumb.x == 23);
  h.move(57, 82);
  h.settle();
  VERIFY(!h.on && h.changes == 2 && std::abs(h.thumb.x - 41) < .01);
  h.move(48, 82);
  h.mouse(false);
  VERIFY(!h.on && h.changes == 2 && h.thumb.press > 0);
  h.settle();
  VERIFY(h.thumb.thumb == Thumb::None);
  h.mouse(true);
  h.move(56, 82); // x=159 equivalent. No preview change, still a click.
  h.mouse(false);
  VERIFY(h.on && h.changes == 3);
  h.ui.theme.reduceMotion = true;
  h.move(66, 82);
  h.mouse(true);
  h.move(57, 82);
  VERIFY(h.thumb.x == 41);
  VERIFY(h.thumb.rail.start == 30 && h.thumb.rail.end == 84);
  h.move(15, 82);
  VERIFY(h.thumb.x == 23 && h.on);
  h.mouse(false);
  VERIFY(!h.on && h.changes == 4 && h.thumb.thumb == Thumb::None);
  h.io.DisplayFramebufferScale = {2, 2};
  h.move(110, 198);
  h.mouse(true);
  VERIFY(h.thumb.thumb == Thumb::Slider && h.thumb.w == 50 && h.thumb.h == 40);
  VERIFY(h.thumb.lens > 7 && h.thumb.scale == 2);
  VERIFY(h.thumb.rail.start == 60 && h.thumb.rail.end == 220);
  VERIFY(h.thumb.rail.y == 396 && h.thumb.rail.halfHeight == 6);
  VERIFY(h.thumb.rail.rgb[0] > h.thumb.rail.rgb[1]);
  for (float w : {80.f, 160.f, 452.f}) {
    float previous = 0;
    for (int i = 0; i <= 1000; ++i) {
      float t = i / 1000.f;
      float length = detail::fillLength(w, 10 + (w - 20) * t, t);
      VERIFY(length >= previous && length <= w);
      if (i == 0 || i == 1000)
        VERIFY(length == w * t);
      previous = length;
    }
  }
  VERIFY(std::abs(detail::fillLength(160, 11.4f, .01f) - 6.4f) < .01f);
  VERIFY(std::abs(detail::fillLength(160, 148.6f, .99f) - 153.6f) < .01f);
  h.move(126, 198);
  VERIFY(std::abs(h.volume - (.5 + 16. / 135)) < 1e-6);
  h.move(142, 198);
  VERIFY(std::abs(h.volume - (.5 + 32. / 135)) < 1e-6);
  h.move(110, 198);
  h.mouse(false);
  VERIFY(h.thumb.thumb == Thumb::None && h.volume == .5f);
  h.io.DisplayFramebufferScale = {1, 1};
  h.ui.theme.opaque = true;
  h.mouse(true);
  VERIFY(h.thumb.thumb == Thumb::None);
  h.mouse(false);
  h.ui.theme.opaque = false;
  h.ui.theme.reduceMotion = false;
  h.mouse(true);
  h.mouse(false);
  VERIFY(h.thumb.thumb == Thumb::Slider && h.thumb.press > 0 && h.thumb.press < 1);
  h.settle();
  VERIFY(h.thumb.thumb == Thumb::None);
  h.click(79, 118);
  VERIFY(h.state == 1);
  h.click(38, 118);
  VERIFY(h.state == 0);
  h.click(38, 158);
  h.click(38, 158);
  VERIFY(h.radio == 1);
  h.move(110, 198);
  h.mouse(true);
  h.move(230, 198);
  VERIFY(h.volume == 1);
  VERIFY(h.thumb.rail.end == 190);
  h.move(10, 198);
  VERIFY(h.thumb.rail.end == h.thumb.rail.start);
  h.mouse(false);
  VERIFY(h.volume == 0);
  h.click(110, 198);
  VERIFY(std::abs(h.volume - .5) < 1e-6);
  h.key(ImGuiKey_End);
  VERIFY(h.volume == 1);
  h.key(ImGuiKey_Home);
  VERIFY(h.volume == 0);
  h.click(40, 236);
  VERIFY(h.steps == 1);
  h.click(40, 250);
  VERIFY(h.steps == 0);
  h.steps = std::numeric_limits<int>::max();
  h.click(40, 236);
  VERIFY(h.steps == std::numeric_limits<int>::max());
  h.click(170, 280);
  VERIFY(h.segment == 2);
  VERIFY(h.find("radio", "Three") && h.find("radio", "Three")->value == "selected");
  h.click(70, 340);
  VERIFY(h.activate("menuitem", "PDF"));
  VERIFY(h.menu == 1 && !h.find("menuitem", "PDF"));
  h.click(70, 340);
  VERIFY(h.find("menuitem", "Text"));
  h.key(ImGuiKey_Escape);
  VERIFY(h.menu == 1 && !h.find("menuitem", "Text"));
  h.click(550, 42);
  VERIFY(h.tab == 2);
  VERIFY(!h.find("row", "Child"));
  h.click(309, 95);
  VERIFY(h.rows[0].expanded);
  VERIFY(h.activate("row", "Child"));
  VERIFY(h.selected == 1);
  h.click(309, 95);
  VERIFY(!h.find("row", "Child"));
  h.click(450, 260);
  VERIFY(h.folder == 1);
  h.move(564 + h.width, 64);
  h.mouse(true);
  h.move(742, 64);
  VERIFY(h.width == 120);
  h.move(560, 64);
  h.mouse(false);
  VERIFY(h.width == 40);
  // Move the third row before the first row. ImGui drag targets need
  // an update while held before the delivery frame.
  h.move(710, 300);
  h.mouse(true);
  h.move(710, 235);
  h.frame();
  h.mouse(false);
  h.frame();
  VERIFY(h.list[0].title == "C" && h.list[1].title == "A" && h.row == 0);
  h.io.AddMouseWheelEvent(0, -1);
  h.frame();
  VERIFY(h.listScroll.y > 0 && h.listScroll.velocity > 0);
  h.ui.theme.reduceMotion = true;
  h.io.AddMouseWheelEvent(0, -10);
  h.frame();
  VERIFY(h.listScroll.y == 82 && h.listScroll.velocity == 0);
  VERIFY(h.find("row", "F") && !h.find("row", "C"));
  h.io.AddMouseWheelEvent(0, 10);
  h.frame();
  VERIFY(h.listScroll.y == 0);
  h.ui.theme.reduceMotion = false;
  h.click(360, 374);
  VERIFY(h.activate("menuitem", "Locked"));
  VERIFY(h.command == 0);
  VERIFY(h.activate("menuitem", "More"));
  VERIFY(h.activate("menuitem", "Export"));
  VERIFY(h.command == 17);
  VERIFY(!h.find("menuitem", "More") && !h.find("menuitem", "Export"));
  h.open = true;
  h.frame();
  h.frame();
  VERIFY(h.activate("button", "Cancel"));
  VERIFY(!h.open && h.dialogResponse == -1);
  h.open = true;
  h.frame();
  h.frame();
  h.key(ImGuiKey_Enter);
  VERIFY(!h.open && h.dialogResponse == 1);
  h.open = true;
  h.message = "First line\nSecond line\nThird line";
  h.frame();
  h.settle();
  auto *panel = h.find("dialog", "Keep changes?");
  auto *cancel = h.find("button", "Cancel");
  auto *save = h.find("button", "Save");
  VERIFY(panel && cancel && save);
  VERIFY(panel->bounds.w == 260 && panel->bounds.h == 154);
  VERIFY(cancel->bounds.x == panel->bounds.x + 16 && cancel->bounds.w == 110);
  VERIFY(save->bounds.x == cancel->bounds.max().x + 8 && save->bounds.h == 28);
  VERIFY(save->bounds.max().y == panel->bounds.max().y - 16);
  for (auto accent : accents) {
    h.ui.theme.accent = rgb(accent.srgb);
    h.frame();
    VERIFY(h.paintedAction(h.ui.theme.accent));
  }
  h.key(ImGuiKey_Escape);
  VERIFY(!h.open && h.dialogResponse == -1);
  h.role = DialogAction::Destructive;
  h.actionLabel = "Turn Off";
  h.open = true;
  h.frame();
  h.settle();
  VERIFY(!h.paintedAction(h.ui.theme.accent));
  VERIFY(h.paintedAction(rgb(0xff383c, 59)));
  h.key(ImGuiKey_Enter);
  VERIFY(h.dialogResponse != 1);
  h.open = true;
  h.frame();
  h.frame();
  VERIFY(h.activate("button", "Turn Off"));
  VERIFY(!h.open && h.dialogResponse == 1);
  h.role = DialogAction::Default;
  h.presentation = Presentation::Information;
  h.message = std::string(2400, 'a');
  h.actionLabel = "OK";
  h.open = true;
  h.frame();
  h.settle();
  VERIFY(!h.find("button", "Cancel") && h.find("scrollbar", "bar"));
  auto *ok = h.find("button", "OK");
  VERIFY(ok && ok->bounds.w == 228 && ok->bounds.max().y <= h.io.DisplaySize.y);
  VERIFY(h.activate("button", "OK") && !h.open);
  h.settle();

  h.presentation = Presentation::Confirmation;
  h.message = "Confirm changes.";
  h.actionLabel = "Save";
  for (int hz : {30, 60, 120}) {
    h.io.DeltaTime = 1.f / hz;
    h.open = true;
    // Include the event frame. A transparent first draw adds one refresh.
    float peak = 0;
    for (int i = 1; i <= hz / 3; ++i) {
      h.frame();
      auto *box = h.find("dialog", "Keep changes?");
      VERIFY(box && box->bounds.w == h.dialogGlass.w);
      auto *button = h.find("button", "Save");
      VERIFY(button && std::abs(button->bounds.w - box->bounds.w * (110.f / 260)) < .01f);
      peak = std::max(peak, box->bounds.w);
      if (i == 1)
        VERIFY(h.dialogPasses == 2 && h.dialogGlass.dialogFade > 0);
    }
    VERIFY(peak >= 262 && peak <= 264.01f);
    VERIFY(h.dialogGlass.w == 260 && h.dialogPasses == 1);
    h.open = false;
    float previous = 0;
    for (int i = 1; i < hz * .295; ++i) {
      h.frame();
      VERIFY(!h.find("button", "Save") && !h.find("dialog", "Keep changes?"));
      VERIFY(h.dialogPasses == 2 && h.dialogGlass.dialogFade > previous);
      previous = h.dialogGlass.dialogFade;
    }
    h.frame();
    VERIFY(h.dialogPasses == 0);
  }

  h.open = true;
  for (float dt : {.012f, .038f, .06f, .04f}) {
    h.io.DeltaTime = dt;
    h.frame();
  }
  VERIFY(std::abs(h.dialogGlass.w - 264) < .01f);
  h.io.AddKeyEvent(ImGuiKey_Escape, true);
  h.frame();
  VERIFY(!h.open && h.dialogResponse == -1 && h.dialogPasses == 2);
  VERIFY(h.dialogGlass.dialogFade > 0);
  h.io.AddKeyEvent(ImGuiKey_Escape, false);
  h.io.DeltaTime = .001f;
  float prior = h.dialogGlass.dialogFade;
  h.open = true;
  h.frame();
  VERIFY(std::abs(h.dialogGlass.dialogFade - prior) < .01f);
  h.ui.theme.reduceMotion = true;
  h.frame();
  VERIFY(h.dialogGlass.w == 260 && h.dialogPasses == 1);
  h.key(ImGuiKey_Escape);
  VERIFY(!h.open && h.dialogPasses == 0);
  h.ui.theme.reduceMotion = false;
  h.io.DeltaTime = .8f; // Returning from a stall should still show the entrance.
  h.open = true;
  h.frame();
  VERIFY(h.dialogPasses == 2 && h.dialogGlass.w > 234 && h.dialogGlass.w < 237);
  h.io.DeltaTime = 1.f / 60;
  h.settle();
  auto bounds = h.find("button", "Cancel")->bounds;
  h.move(bounds.x + 20, bounds.y + 14);
  h.mouse(true);
  VERIFY(h.dialogPasses == 1);
  h.mouse(false);
  VERIFY(!h.open && h.dialogPasses == 2 && h.dialogGlass.dialogFade > 0);
  h.ui.theme.reduceMotion = true;
  h.open = true;
  h.frame();
  VERIFY(h.dialogGlass.w == 260 && h.dialogPasses == 1);
  return 0;
}
} // namespace
int main() {
  ImGui::CreateContext();
  int code = test();
  ImGui::DestroyContext();
  return code;
}
