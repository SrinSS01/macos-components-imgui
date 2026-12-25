#include "app.hpp"
#include <array>
#include <filesystem>
#include <fstream>
#include <imgui_internal.h> // ActivateItemByID for headless keyboard focus probes.
#include <iomanip>
#include <macui/field.hpp>
#include <macui/pickers.hpp>
#include <macui/selection.hpp>
#include <macui/tokens.hpp>
#include <macui/views.hpp>
#include <stdexcept>
using namespace MacUI;
static void backdrop(Context &ui, std::string &bg) {
  Rect panel{0, 0, 320, 160};
  if (bg == "photo")
    photograph(ui.draw, panel.min(), panel.max(), true);
  else if (bg == "checker")
    ui.checker(panel);
  else if (bg.starts_with("bars-")) {
    bool vertical = bg.starts_with("bars-vertical");
    float shift = bg.ends_with("-shift") ? 4 : 0;
    for (int i = 0; i <= (vertical ? 40 : 20); ++i) {
      float pos = i * 8 - shift;
      ui.fill(vertical ? Rect{pos, 0, 8, 160} : Rect{0, pos, 320, 8},
              rgb(i % 2 ? 0xdfdfdf : 0x202020));
    }
  } else if (bg == "gradient" || bg == "vertical") {
    bool v = bg == "vertical";
    int n = v ? 160 : 320;
    for (int i = 0; i < n; i++)
      ui.fill(v ? Rect{0, float(i), 320, 1} : Rect{float(i), 0, 1, 160},
              rgb(int(std::round(i * 255. / (n - 1))) * 0x010101));
  } else if (bg == "rg")
    ui.draw->AddRectFilledMultiColor(panel.min(), panel.max(), rgb(0), rgb(0xff0000),
                                     rgb(0xffff00), rgb(0x00ff00));
  else if (bg == "text") {
    ui.fill(panel, rgb(0xeeeeee));
    for (int y = 0; y < 160; y += 20)
      ui.text({6, float(y), 314, 20}, "Optics 0123456789  Refraction and shadows", 14, rgb(0),
              false, 2);
  } else if (bg == "stripes") {
    ui.fill(panel, rgb(0xeeeeee));
    for (int x = 0; x < 320; x += 2)
      ui.fill({float(x), 0, 1, 160}, rgb(0));
  } else {
    if (bg == "white")
      bg = "#ffffff";
    if (bg == "black")
      bg = "#000000";
    if (bg == "grey")
      bg = "#808080";
    if (bg == "red")
      bg = "#ff0000";
    if (bg == "blue")
      bg = "#0000ff";
    if (bg.empty() || bg[0] != '#')
      throw std::runtime_error("Unknown background");
    ui.fill(panel, rgb(std::stoul(bg.substr(1), nullptr, 16)));
  }
}
// Replay the event locations and schedule from reference/measurements/held.
// frame counts completed frames before ImGui::NewFrame.
ImVec2 App::trackingInput(ImGuiIO &io) {
  bool slider = sample.ends_with("/slider"), click = sample.starts_with("click/");
  int steps = click ? 0 : int(frame >= 42) + int(frame >= 69);
  ImVec2 pos{slider ? 160.f + 16 * steps : 151.f + 9 * steps, 80};
  // Endpoint and stripe trials follow the local NSSliderCell probe.
  if (slider && frame >= 42 && sample.find("/lens/") != std::string::npos) {
    const auto trial = std::filesystem::path(sample).parent_path().filename().string();
    pos.x = trial == "min"             ? 80
            : trial == "max"           ? 240
            : trial == "low"           ? 106
            : trial == "high"          ? 214
            : trial == "one"           ? 93.85f
            : trial == "five"          ? 99.25f
            : trial == "quarter"       ? 126.25f
            : trial == "almost"        ? 226.15f
            : trial.ends_with("-drag") ? 176
                                       : 160;
  }
  if (switchProbe())
    pos = {31.f + 9 * steps, 20};
  io.AddMousePosEvent(pos.x, pos.y);
  if (frame == 6)
    io.AddMouseButtonEvent(0, true);
  if (frame == (click ? 11 : 99))
    io.AddMouseButtonEvent(0, false);
  return pos;
}
void fixture(Context &ui, App &app) {
  auto path = std::filesystem::path(app.sample);
  auto id = path.filename().string(), group = path.parent_path().generic_string();
  // Replay a full prefix on every invocation, using the widget's ordinary
  // persistent state. The last frame is the one read back by the host.
  const bool motion = group == "motion";
  if (motion) {
    constexpr std::array rates{30, 120, 75, 60, 90};
    const int fixed = id == "30" ? 30 : id == "60" ? 60 : id == "120" ? 120 : 0;
    if (!fixed && id != "variable")
      throw std::runtime_error("Unknown switch replay cadence");
    auto step = [&](int n) { return 1.0 / (fixed ? fixed : rates[n % rates.size()]); };
    // One off sample precedes retargeting at t=0 with zero elapsed time.
    // The first positive interval belongs wholly to the new target.
    ui.delta = app.frame > 2 ? step(app.frame - 3) : 0;
    ui.time = app.frame == 1 ? -step(0) : 0;
    for (int i = 0; i < app.frame - 2; ++i)
      ui.time += step(i);
    id = "toggle";
  }
  if (app.tracking()) {
    if (id != "toggle" && id != "slider")
      throw std::runtime_error("Expected a slider or toggle tracking fixture");
    group = group.substr(group.find('/') + 1);
  }
  const bool inactive = group == "inactive" || group.starts_with("inactive/");
  if (group.starts_with("inactive/"))
    group.erase(0, 9);
  bool dark = group == "dark" || group.starts_with("dark/"), disabled = group == "disabled",
       off = group == "off";
  ui.theme.dark = dark;
  ui.theme.active = !inactive;
  ui.disabled = disabled;
  std::string state = disabled || off || group == "hovered" || group == "pressed" ||
                              group == "selected" || group == "focused"
                          ? group
                          : "normal";
  if (motion)
    state = "off-to-on";
  if (app.tracking()) {
    const bool click = app.sample.starts_with("click/");
    state = app.frame <= 6                  ? "normal"
            : app.frame > (click ? 11 : 99) ? "released"
            : app.frame <= 42               ? "pressed"
                                            : "dragging";
  }
  auto acc = accents[2];
  for (auto a : accents)
    if (group == "accent/" + std::string(a.name))
      acc = a;
  if (group.find("/blue/lens/") != std::string::npos)
    acc = accents[0];
  if (app.switchProbe())
    acc = {"green4x", 0x34c759};
  ui.theme.accent = rgb(acc.srgb);
  size_t k = 2;
  for (size_t i = 0; i < std::size(sizes); ++i)
    if (group == sizes[i].name)
      k = i;
  const auto size = sizes[k];
  // Intrinsic dimensions from the 25F84 control-size series (in points).
  constexpr float menuWidths[] = {83, 91, 99, 107, 121}, checkWidths[] = {46, 54, 63, 65, 65},
                  radioWidths[] = {47, 55, 65, 67, 67};
  constexpr float markHeights[] = {12, 14, 16, 18, 18}, sliderHeights[] = {12, 14, 16, 20, 20};
  constexpr float segmentWidths[] = {130, 142, 148, 160, 184},
                  spinnerWidths[] = {10, 16, 32, 32, 32};
  auto centered = [](float width, float height) {
    return Rect{std::floor(160 - width / 2), 160 - std::floor(80 - height / 2) - height, width,
                height};
  };
  ui.theme.size = size.font / 13;
  std::string bg = id == "glass" ? group.find("optics/") != std::string::npos
                                       ? path.parent_path().filename().string()
                                       : "checker"
                   : dark        ? "#222222"
                                 : "#eeeeee";
  if (app.tracking() && dark)
    bg = "#2c2c2e";
  if (group.find("/lens/") != std::string::npos) {
    auto trial = path.parent_path().filename().string();
    if (trial.ends_with("-drag"))
      trial.resize(trial.size() - 5);
    if (trial.starts_with("horizontal") || trial.starts_with("vertical"))
      bg = "bars-" + trial;
  }
  // A solitary date or time editor otherwise receives default keyboard
  // navigation focus and paints a segment selection before any interaction.
  if (id == "date" || id == "time")
    ImGui::SetWindowFocus(nullptr);
  bool overlap = bg == "overlap" || bg == "photoOverlap";
  if (overlap)
    bg = bg == "overlap" ? "checker" : "photo";
  if (app.switchProbe())
    bg = "#1c1c1e";
  backdrop(ui, bg);
  ui.baseline = 0;
  Rect r{};
  bool yes = motion ? app.frame >= 2 : !off;
  int choice = 0, n = off ? 0 : id == "mixed" ? 2 : 1;
  float val = .5f;
  if (id == "glass" || id == "swiftGlass") {
    r = {60, 44, 200, 72};
    ui.glass({r.x, r.y, r.w, r.h, 24});
    if (overlap)
      ui.glass({150, 72, 136, 64, 22});
  } else if (id == "button" || id == "prominent" || id == "swiftButton" || id == "toggleButton")
    ui.button(
        "b",
        r = {std::floor(160 - size.width / 2), 80 - size.height / 2, size.width, size.height},
        "Continue",
        id == "prominent" || (id == "toggleButton" && !off) ? Style::Prominent
                                                            : Style::Standard);
  else if (id == "destructive")
    ui.button("b", r = {128, 68, 64, 24}, "Delete", Style::Destructive);
  else if (id == "borderless")
    ui.button("b", r = {130, 72, 59, 16}, "Continue", Style::Borderless);
  else if (id == "circular")
    ui.button("b", r = {151, 68, 17, 24}, "+", Style::Circular);
  else if (id == "disclosure") {
    bool expanded = state == "selected";
    disclosure(ui, "d", r = {153, 74, 13, 13}, expanded);
  } else if (id == "separator")
    separator(ui, r = {60, 79, 200, 2});
  else if (id == "group") {
    r = {60, 44, 200, 72};
    MacUI::groupBox(ui, r, "Settings");
  } else if (id == "editor") {
    std::string content = "First line\nSecond line";
    field(ui, "f", r = {60, 44, 200, 72}, content, Field::Multiline);
  } else if (id == "swiftToggle") {
    r = {108, 68, 103, 24};
    ui.text({r.x, r.y, 48, 24}, "Enable");
    ui.toggle("switch", {157, 68, 54, 24}, yes);
  } else if (id == "pulldown")
    commands(ui, "Options", r = {112, 68, 96, 24}, {{"Settings", "", 1}, {"About", "", 2}});
  else if (id == "date") {
    int y = 2024, m = 1, d = 1;
    datePicker(ui, "date", r = {111, 67, 98, 26}, y, m, d);
  } else if (id == "time") {
    int h = 12, m = 34, s = 56;
    timePicker(ui, "time", r = {108, 67, 103, 26}, h, m, s);
  } else if (id == "color") {
    auto c = rgb(0x4488cc);
    colorPicker(ui, "color", r = {138, 68, 44, 24}, c);
  } else if (id == "combo") {
    std::string value = "One";
    combo(ui, "combo", r = centered(160, size.height), value, {"One", "Two", "Three"});
  } else if (id == "icon")
    ui.button("b", r = {143, 68, 33, 24}, "+");
  else if (id == "help")
    ui.button("b", r = {148, 68, 24, 24}, "?", Style::Circular);
  else if (id == "label")
    ui.text(r = {142, 72, 35, 16}, "Hello", 13, 0, true);
  else if (id == "toggle")
    ui.toggle("switch", r = app.switchProbe() ? Rect{13, 8, 54, 24} : centered(54, 24),
              app.tracking() ? app.switchValue : yes,
              static_cast<ControlSize>(k));
  else if (id == "menu")
    ui.menu("m", r = centered(menuWidths[k], size.height), {"Options", "Settings", "About"},
            choice);
  else if (id == "popover")
    ui.popover(r = {80, 49, 160, 64}, "Details");
  else if (id == "checkbox" || id == "mixed")
    check(ui, "c", r = centered(checkWidths[k], markHeights[k]), "Enable", n);
  else if (id == "radio")
    check(ui, "c", r = centered(radioWidths[k], markHeights[k]), "Choice", n, true);
  else if (id == "slider")
    slider(ui, "s", r = centered(160, sliderHeights[k]),
           app.tracking() ? app.sliderValue : val);
  else if (id == "stepper")
    stepper(ui, "s", r = {150, 67, 20, 26}, choice);
  else if (id == "segmented")
    segments(ui, "s", r = centered(segmentWidths[k], size.height), {"One", "Two", "Three"}, n);
  else if (id == "level")
    level(ui, r = {80, 71, 160, 18}, val);
  else if (id == "progress")
    progress(ui, r = centered(160, k < 2 ? 12 : 20), val);
  else if (id == "spinner")
    spinner(ui, r = centered(spinnerWidths[k], spinnerWidths[k]));
  else if (id == "text" || id == "search" || id == "secure" || id == "numeric") {
    // Keyboard focus and activation select the initial value. Confirm the
    // editing state below, so a lost input event cannot pass as focused.
    const bool focusRequested = state == "focused" || state == "selected";

    std::string value = id == "search" && state != "selected" ? ""
                        : id == "numeric"                     ? "42"
                                                              : "Hello";
    r = id == "numeric" ? Rect{112, 68, 96, 24}
                        : centered(160, id == "search" ? size.height : 24);
    if (focusRequested && app.frame == 2) {
      ImGui::SetKeyboardFocusHere();
      ImGui::ActivateItemByID(ImGui::GetID("f"));
    }
    field(ui, "f", r, value,
          id == "search"    ? Field::Search
          : id == "secure"  ? Field::Secure
          : id == "numeric" ? Field::Numeric
                            : Field::Text,
          id == "search" ? "Search" : "Name");
    if (focusRequested && app.frame == app.limit) {
      ImGui::PushID("f");
      auto *s = ImGui::GetStateStorage();
      bool ok = s->GetBool(ImGui::GetID("editing")) && ui.semantics.back().focused;
      if (state == "selected")
        ok = ok && s->GetInt(ImGui::GetID("caret")) != s->GetInt(ImGui::GetID("anchor"));
      ImGui::PopID();
      if (!ok)
        throw std::runtime_error("Field focus or selection not established");
    }
  } else
    throw std::runtime_error("Unknown sample");
  if (app.frame == app.limit && !app.output.empty()) {
    if ((state == "pressed" || state == "dragging") && !ImGui::IsItemActive())
      throw std::runtime_error("Press not established");
    if (state == "hovered" && !ImGui::IsItemHovered())
      throw std::runtime_error("Hover not established");
    std::ofstream f(std::filesystem::path(app.output).replace_extension(".json"));
    f << R"({"targetBuild":"25F84","active":)" << (ui.theme.active ? "true" : "false")
      << R"(,"scale":)" << (app.switchProbe() ? 4 : 1) << R"(,"width":320,"height":160,"colorSpace":"sRGB","state":")" << state
      << R"(","controlSize":")" << size.name << R"(","appearance":")"
      << (dark ? "dark" : "light") << R"(","component":")" << id << R"(","background":")" << bg
      << R"(","frame":[)" << r.x << "," << r.y << "," << r.w << "," << r.h << "]";
    {
      char code[10];
      snprintf(code, sizeof code, "#%06x", acc.srgb);
      f << R"(,"accent":")" << code
        << R"(","increaseContrast":false,"reduceMotion":false,"reduceTransparency":false)";
    }
    f << R"(,"capture":"Vulkan","pointerInside":)"
      << (app.tracking() || state == "pressed" || state == "hovered" ? "true" : "false");
    if (app.tracking())
      f << R"(,"frameIndex":)" << app.frame << R"(,"value":)"
        << std::fixed << std::setprecision(6) << (id == "slider" ? app.sliderValue : float(app.switchValue));
    if (motion)
      f << R"(,"seconds":)" << std::setprecision(17) << ui.time;
    if (overlap)
      f << R"(,"frontFrame":[150,72,136,64],"frontRadius":22)";
    if (bg == "photo")
      f << R"(,"photoViewport":[140,120,320,160])";
    if (ui.baseline)
      f << ",\"baseline\":" << ui.baseline;
    f << "}\n";
  }
}
