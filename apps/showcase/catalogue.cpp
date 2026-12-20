#include "studio.hpp"
#include <filesystem>
#include <fstream>
#include <cctype>
namespace {
struct Sample {
  const char *title;
  const char *id;
};
const Sample samples[] = {{"Push button", "button"},
                          {"Default action", "prominent"},
                          {"Destructive", "destructive"},
                          {"Borderless", "borderless"},
                          {"Icon", "icon"},
                          {"Circular", "circular"},
                          {"Help", "help"},
                          {"Toggle button", "toggleButton"},
                          {"Switch", "toggle"},
                          {"Checkbox", "checkbox"},
                          {"Mixed checkbox", "mixed"},
                          {"Radio", "radio"},
                          {"Disclosure", "disclosure"},
                          {"Slider", "slider"},
                          {"Stepper", "stepper"},
                          {"Segments", "segmented"},
                          {"Progress", "progress"},
                          {"Capacity", "level"},
                          {"Activity", "spinner"},
                          {"Text field", "text"},
                          {"Secure field", "secure"},
                          {"Search", "search"},
                          {"Text editor", "editor"},
                          {"Numeric field", "numeric"},
                          {"Combo box", "combo"},
                          {"Date", "date"},
                          {"Time", "time"},
                          {"Color well", "color"},
                          {"Pop-up", "menu"},
                          {"Pull-down", "pulldown"},
                          {"Popover", "popover"},
                          {"Label", "label"},
                          {"Group box", "group"},
                          {"Separator", "separator"},
                          {"Glass", "glass"},
                          {"SwiftUI button", "swiftButton"},
                          {"SwiftUI switch", "swiftToggle"},
                          {"SwiftUI glass", "swiftGlass"}};
std::string status(const std::string &stem) {
  std::ifstream f(std::filesystem::path(MACUI_ROOT) / "tests/visual/current/report" / stem /
                  "metrics.json");
  for (std::string line; std::getline(f, line);)
    if (line.starts_with("  \"status\": \"")) {
      auto start = line.find(':') + 3;
      return line.substr(start, line.find('"', start) - start);
    }
  return "No paired capture";
}
std::string lowerCase(std::string s) {
  for (auto &c : s)
    c = (char)std::tolower((unsigned char)c);
  return s;
}
struct Demo {
  int selected = 0, count = 0, mark = 1, option = 0, year = 2024, month = 1, day = 1, hour = 12,
      minute = 34, second = 56;
  bool on = true;
  float amount = .5f;
  Color color = rgb(0x4488cc);
  std::string value = "Hello", result;
  void reset(int index) {
    *this = Demo{};
    selected = index;
    std::string id = samples[selected].id;
    result = status(id);
    if (id == "mixed")
      mark = 2;
    if (id == "disclosure")
      on = false;
    if (id == "search")
      value = "";
    if (id == "editor")
      value = "First line\nSecond line";
    if (id == "numeric")
      value = "42";
    if (id == "combo")
      value = "One";
    if (id == "segmented")
      option = 1;
  }
  void render(Context &u, Rect r) {
    auto at = [&](float w, float h) {
      return Rect{std::floor(r.x + (r.w - w) / 2), std::floor(r.y + (r.h - h) / 2), w, h};
    };
    std::string id = samples[selected].id;
    bool action = false;
    if (id == "toggle" || id == "swiftToggle") {
      auto b = at(54, 24);
      if (id == "swiftToggle") {
        b.x += 24;
        u.text({b.x - 49, b.y, 48, 24}, "Enable");
      }
      action = u.toggle("on", b, on);
    } else if (id == "checkbox" || id == "mixed")
      action = check(u, "c", at(63, 16), "Enable", mark);
    else if (id == "radio") {
      action = check(u, "r", at(65, 16), "Choice", mark, true);
    } else if (id == "disclosure")
      action = disclosure(u, "d", at(14, 14), on);
    else if (id == "slider")
      action = slider(u, "s", at(160, 16), amount);
    else if (id == "stepper")
      action = stepper(u, "st", at(20, 26), mark);
    else if (id == "segmented")
      action = segments(u, "seg", at(148, 24), {"One", "Two", "Three"}, option);
    else if (id == "progress")
      progress(u, at(160, 20), amount);
    else if (id == "level")
      level(u, at(160, 18), amount);
    else if (id == "spinner")
      spinner(u, at(32, 32));
    else if (id == "date")
      action = datePicker(u, "date", at(98, 26), year, month, day);
    else if (id == "time")
      action = timePicker(u, "time", at(103, 26), hour, minute, second);
    else if (id == "color")
      action = colorPicker(u, "color", at(44, 24), color);
    else if (id == "menu")
      action = u.menu("menu", at(114, 24), {"Options", "Settings", "About"}, option);
    else if (id == "pulldown")
      action = commands(u, "Options", at(96, 24), {{"Settings", "", 1}, {"About", "", 2}});
    else if (id == "popover")
      u.popover(at(160, 64), "Details");
    else if (id == "combo")
      action = combo(u, "combo", at(160, 24), value, {"One", "Two", "Three"});
    else if (id == "text" || id == "search" || id == "editor" || id == "numeric" ||
             id == "secure") {
      auto kind = id == "search"    ? Field::Search
                  : id == "numeric" ? Field::Numeric
                  : id == "secure"  ? Field::Secure
                  : id == "editor"  ? Field::Multiline
                                    : Field::Text;
      action =
          field(u, "input", id == "editor" ? at(200, 72) : at(id == "numeric" ? 96 : 160, 24),
                value, kind, id == "search" ? "Search" : "Name");
    } else if (id == "label")
      u.text(at(35, 16), "Hello", 13, 0, true);
    else if (id == "group")
      groupBox(u, at(200, 72), "Settings");
    else if (id == "separator")
      separator(u, at(200, 2));
    else if (id == "glass" || id == "swiftGlass") {
      auto b = at(200, 72);
      u.glass({b.x, b.y, b.w, b.h, 24});
    } else {
      auto style = id == "prominent" || (id == "toggleButton" && on) ? Style::Prominent
                   : id == "destructive"                             ? Style::Destructive
                   : id == "borderless"                              ? Style::Borderless
                   : id == "help" || id == "circular"                ? Style::Circular
                                                                     : Style::Standard;
      action = u.button("b",
                        at(id == "help" || id == "circular" ? 24
                           : id == "icon"                   ? 33
                           : id == "destructive"            ? 64
                                                            : 79,
                           24),
                        id == "help"                       ? "?"
                        : id == "icon" || id == "circular" ? "+"
                        : id == "destructive"              ? "Delete"
                                                           : "Continue",
                        style);
      if (action && id == "toggleButton")
        on = !on;
    }
    if (action)
      count++;
  }
};
} // namespace
void catalogue(Context &u, Rect r) {
  static Demo demo;
  static std::string query;
  static ScrollState scrollState;
  static bool disabled = false;
  if (demo.result.empty())
    demo.reset(0);
  float w = 202;
  if (field(u, "filter", {r.x, r.y, w, 26}, query, Field::Search, "Filter samples"))
    scrollState = {};
  std::vector<int> filtered;
  for (int i = 0; i < std::size(samples); ++i)
    if (lowerCase(std::string(samples[i].title) + " " + samples[i].id).find(lowerCase(query)) !=
        std::string::npos)
      filtered.push_back(i);
  scroll(u, "index", {r.x, r.y + 38, w, r.h - 38}, filtered.size() * 32, scrollState,
         [&](float offset) {
           if (filtered.empty())
             u.text({r.x + 8, r.y + 50, w - 9, 22}, "No matching samples");
           for (int k = 0; k < filtered.size(); k++) {
             int j = filtered[k];
             Rect b{r.x, r.y + 38 + k * 32 - offset, w - 10, 30};
             if (b.y + 30 < r.y + 38 || b.y > r.max().y)
               continue;
             auto h = u.hit(samples[j].id, b, "option", samples[j].title);
             bool current = j == demo.selected;
             if (h.clicked) {
               demo.reset(j);
               disabled = false;
             }
             if (current || h.over)
               u.fill(b, current ? u.theme.accent : u.theme.face(), 7);
             u.text({b.x + 12, b.y, b.w - 12, 30}, samples[j].title, 13,
                    current ? rgb(0xffffff) : 0);
           }
         });
  Rect right{r.x + w + 22, r.y, r.w - w - 22, r.h};
  strong(u, {right.x, right.y, right.w - 100, 26}, samples[demo.selected].title, 18);
  if (u.button("reset", {right.max().x - 70, r.y, 70, 25}, "Reset")) {
    demo.reset(demo.selected);
    disabled = false;
  }
  Rect stage{right.x, r.y + 49, right.w, r.h - 242};
  std::string id = samples[demo.selected].id;
  if (id == "glass")
    u.checker(stage);
  else
    u.fill(stage, rgb(u.theme.dark ? 0x222222 : 0xeeeeee), 13);
  ImGui::PushID(demo.selected);
  u.disabled = disabled;
  u.draw->PushClipRect(stage.min(), stage.max(), true);
  demo.render(u, stage);
  u.draw->PopClipRect();
  u.disabled = false;
  ImGui::PopID();
  auto y = stage.max().y + 17;
  group(u, {right.x, y, right.w, 158});
  setting(u, {right.x, y, right.w, 50}, "Disabled");
  u.toggle("disable", {right.max().x - 70, y + 13, 54, 24}, disabled);
  if (id == "progress" || id == "level") {
    setting(u, {right.x, y + 50, right.w, 50}, "Value");
    slider(u, "amount", {right.max().x - 175, y + 67, 155, 16}, demo.amount);
  } else {
    setting(u, {right.x, y + 50, right.w, 50}, "Changes");
    u.text({right.max().x - 65, y + 50, 54, 50}, std::to_string(demo.count), 13, 0, true);
  }
  u.text({right.x + 16, y + 100, right.w - 32, 58},
         "Archived light reference   ·   " + demo.result, 12, u.theme.muted());
}
