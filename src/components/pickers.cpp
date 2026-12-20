#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <imgui_internal.h> // Prevent arrow edits from triggering navigation.
#include <macui/field.hpp>
#include <macui/pickers.hpp>

namespace MacUI {
namespace {
int days(int y, int m) {
  using namespace std::chrono;
  return unsigned((year(y) / month(unsigned(m)) / last).day());
}
std::string two(int i) { return (i < 10 ? "0" : "") + std::to_string(i); }
void chevron(Context &ui, ImVec2 p, float w, float h, Color c, float thickness) {
  ui.draw->AddLine({p.x - w, p.y - h / 2}, {p.x, p.y + h / 2}, c, thickness);
  ui.draw->AddLine({p.x, p.y + h / 2}, {p.x + w, p.y - h / 2}, c, thickness);
}

bool calendar(Context &ui, const char *id, Rect r, bool clock, int &a, int &b, int &c) {
  auto initial = std::array{a, b, c};
  if (clock) {
    a = std::clamp(a, 0, 23);
    b = std::clamp(b, 0, 59);
    c = std::clamp(c, 0, 59);
  } else {
    a = std::clamp(a, 1, 9999);
    b = std::clamp(b, 1, 12);
    c = std::clamp(c, 1, days(a, b));
  }
  ImGui::PushID(id);
  auto *storage = ImGui::GetStateStorage();
  auto segment = ImGui::GetID("segment"), digits = ImGui::GetID("digits"),
       expiry = ImGui::GetID("expiry");
  int i = storage->GetInt(segment, 0);
  int n = clock ? 4 : 3;
  i = std::clamp(i, 0, n - 1);
  float s = r.h / 26, fs = 13 * s;
  Rect body{r.x, r.y + 3 * s, r.w - 24 * s, r.h - 2 * s},
      step{r.x + r.w - 20 * s, r.y + 2 * s, 20 * s, r.h};
  auto focus = ui.hit("input", body, clock ? "time" : "date", id);
  // Input and stepper are separate focusable items. Store only an index
  // because registering either stepper may reallocate the semantics array.
  const auto semanticIndex = ui.semantics.size() - 1;
  Rect up{step.x, step.y, step.w, step.h / 2};
  auto increase = ui.hit("plus", up, "button", "Increment");
  auto decrease =
      ui.hit("minus", {step.x, step.y + step.h / 2, step.w, step.h / 2}, "button", "Decrement");
  int delta = int(increase.clicked) - int(decrease.clicked);
  bool active = focus.focus && !ui.disabled;
  auto key = [](ImGuiKey k) { return ImGui::IsKeyPressed(k); };
  const float unit = body.w / (clock ? 79 : 74);
  auto offset = [&](int k) { return k * 20 * unit; };
  int old = i;
  if (active) {
    if (focus.over && ImGui::IsMouseClicked(0))
      i = std::clamp(int((ImGui::GetIO().MousePos.x - body.x) / (20 * unit)), 0, n - 1);
    if (key(ImGuiKey_RightArrow) || key(ImGuiKey_LeftArrow) || key(ImGuiKey_UpArrow) ||
        key(ImGuiKey_DownArrow)) {
      ImGui::NavMoveRequestCancel();
      i = (i + n + int(key(ImGuiKey_RightArrow)) - int(key(ImGuiKey_LeftArrow))) % n;
      delta += int(key(ImGuiKey_UpArrow)) - int(key(ImGuiKey_DownArrow));
    }
  }
  if (old != i || delta)
    storage->SetInt(digits, 0);
  int *parts[3] = {clock ? &a : &b, clock ? &b : &c, clock ? &c : &a};
  int hi[] = {clock ? 23 : 12, clock ? 59 : days(a, b), clock ? 59 : 9999};
  int lo = clock ? 0 : 1;
  if (delta) {
    if (i == 3)
      a = (a + 12) % 24;
    else {
      int &v = *parts[i];
      v += delta;
      if (v > hi[i])
        v = lo;
      if (v < lo)
        v = hi[i];
    }
  }
  if (active) {
    if (i == 3) {
      if (key(ImGuiKey_A))
        a %= 12;
      if (key(ImGuiKey_P))
        a = a % 12 + 12;
    } else {
      int typed = -1;
      for (int k = 0; k < 10; k++)
        if (key(ImGuiKey(ImGuiKey_0 + k)) || key(ImGuiKey(ImGuiKey_Keypad0 + k)))
          typed = k;
      if (typed >= 0) {
        int count = ui.time > storage->GetFloat(expiry) ? 0 : storage->GetInt(digits);
        int &v = *parts[i];
        int candidate = typed + (count ? storage->GetInt(ImGui::GetID("entry")) * 10 : 0);
        int limit = clock && i == 0 ? 12 : hi[i];
        if (candidate > limit) {
          count = 0;
          candidate = typed;
        }
        if (clock && i == 0) {
          if (candidate != 0)
            v = (v >= 12 ? 12 : 0) + candidate % 12;
        } else if (candidate >= lo)
          v = candidate;
        if (++count == (!clock && i == 2 ? 4 : 2)) {
          count = 0;
          i = (i + 1) % n;
        }
        storage->SetInt(ImGui::GetID("entry"), candidate);
        storage->SetInt(digits, count);
        storage->SetFloat(expiry, float(ui.time + 1));
      }
    }
  }
  if (!clock)
    c = std::min(c, days(a, b));
  storage->SetInt(segment, i);
  bool dark = ui.theme.dark;
  auto ink = ui.disabled ? ui.theme.muted() : rgb(dark ? 0xdedede : 0x262626);
  ui.fill(body.inset(-1), active ? ui.theme.accent : rgb(dark ? 0x2c2c2c : 0xe3e3e3), 7 * s);
  ui.fill(body, rgb(dark ? 0x2d2d2d : clock ? 0xf5f5f5 : 0xf6f6f6), 6 * s);
  std::array<std::string, 4> text{std::to_string(b), std::to_string(c), std::to_string(a), ""};
  if (clock)
    text = {std::to_string((a + 11) % 12 + 1), two(b), two(c), a >= 12 ? "PM" : "AM"};
  std::string label;
  for (int k = 0; k < n; k++) {
    Rect part{body.x + offset(k), body.y, (k == n - 1 ? body.w - offset(k) : 18 * unit),
              body.h};
    if (active && i == k)
      ui.fill(part.inset(1), ui.theme.accent, 4 * s);
    const float width = ImGui::GetFont()->CalcTextSizeA(fs, FLT_MAX, 0, text[k].c_str()).x;
    if (!clock && k < 2) {
      float margin = std::max(0.f, part.w - width);
      part.x += margin;
      part.w -= margin;
    }
    ui.text(part, text[k], fs, active && i == k ? rgb(0xffffff) : ink, clock);
    label += text[k];
    if (k < 2) {
      auto sep = clock ? ":" : "/";
      label += sep;
      ui.text({body.x + offset(k + 1) - 3 * unit, body.y, 7 * unit, body.h}, sep, fs, ink,
              true);
    }
  }
  ui.semantics[semanticIndex].value = label;
  ui.fill(step, rgb(dark ? 0x323232 : 0xdcdcdc), 6 * s);
  if (increase.down || decrease.down)
    ui.fill({step.x, increase.down ? step.y : step.y + step.h / 2, step.w, step.h / 2},
            rgb(0, 26), 5 * s);
  ui.fill({step.x + 3 * s, step.y + 13 * s, step.w - 6 * s, s}, rgb(dark ? 0xffffff : 0, 22));
  for (int d : {-1, 1})
    chevron(ui, {step.x + step.w / 2, step.y + (13 + 6 * d) * s}, 5 * s, d * 5 * s, ink,
            1.6f * s);
  ImGui::PopID();
  return initial != std::array{a, b, c};
}

// A transparent ImGui popup supplies stacking and dismissal. Draw every
// visible element using our own draw list, including the background.
struct Panel {
  Context &ui;
  ImDrawList *saved = nullptr;
  Rect bounds{};
  Panel(Context &ctx, Rect anchor, float w, float h) : ui(ctx) {
    ImVec2 d = ImGui::GetIO().DisplaySize;
    float x = std::max(0.f, std::min(anchor.x, d.x - w));
    float y = anchor.y + anchor.h + 4;
    if (y + h > d.y)
      y = std::max(0.f, anchor.y - h - 4);
    ImGui::SetNextWindowPos({x, y});
    ImGui::SetNextWindowSize({w, h});
    if (!ImGui::BeginPopup("panel",
                           ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoDecoration |
                               ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollWithMouse))
      return;
    saved = ui.draw;
    ui.draw = ImGui::GetWindowDrawList();
    auto p = ImGui::GetWindowPos();
    bounds = {p.x, p.y, w, h};
    ui.draw->PushClipRectFullScreen();
    for (int i = 10; i > 0; --i)
      ui.fill(bounds.inset(-i), rgb(0, 3), 13 + i);
    ui.fill(bounds, rgb(ui.theme.dark ? 0x333335 : 0xf7f7f7), 13);
    ui.draw->PushClipRect(bounds.min(), bounds.max(), true);
  }
  ~Panel() {
    if (!saved)
      return;
    ui.draw->PopClipRect();
    ui.draw->PopClipRect();
    ui.draw = saved;
    ImGui::EndPopup();
  }
};
} // namespace
bool datePicker(Context &ui, const char *id, Rect r, int &year, int &month, int &day) {
  return calendar(ui, id, r, false, year, month, day);
}
bool timePicker(Context &ui, const char *id, Rect r, int &hour, int &minute, int &second) {
  return calendar(ui, id, r, true, hour, minute, second);
}

bool colorPicker(Context &ui, const char *id, Rect r, Color &color) {
  auto old = color;
  ImGui::PushID(id);
  auto h = ui.hit("well", r, "colorwell", id);
  ui.fill(r, rgb(ui.theme.dark ? 0x383838 : 0xd7d7d7), r.h / 2);
  Rect swatch = r.inset(r.h / 8);
  ui.fill(swatch, color, swatch.h / 2);
  ui.outline(swatch, rgb(0, 25), swatch.h / 2);
  if (h.clicked)
    ImGui::OpenPopup("panel");
  {
    Panel panel(ui, r, 232, 136);
    if (panel.saved) {
      const auto p = panel.bounds;
      char hex[16];
      std::snprintf(hex, sizeof(hex), "#%02X%02X%02X", color & 255, (color >> 8) & 255,
                    (color >> 16) & 255);
      ui.fill({p.x + 12, p.y + 12, 28, 20}, color, 6);
      ui.text({p.x + 50, p.y + 10, 100, 24}, hex);
      if (ui.button("done", {p.x + 159, p.y + 9, 60, 24}, "Done", Style::Prominent))
        ImGui::CloseCurrentPopup();
      for (int i = 0; i < 3; i++) {
        const char *channel = i == 0 ? "R" : i == 1 ? "G" : "B";
        Rect line{p.x + 35, p.y + 41 + i * 29, 145, 24};
        auto slider = ui.hit(channel, line, "slider");
        int v = (color >> (8 * i)) & 255;
        if (slider.down)
          v = int(std::round(
              255 * std::clamp((ImGui::GetIO().MousePos.x - line.x) / line.w, 0.f, 1.f)));
        if (slider.focus && (ImGui::IsKeyPressed(ImGuiKey_LeftArrow) ||
                             ImGui::IsKeyPressed(ImGuiKey_RightArrow))) {
          ImGui::NavMoveRequestCancel();
          v = std::clamp(v + (ImGui::IsKeyPressed(ImGuiKey_LeftArrow) ? -1 : 1), 0, 255);
        }
        auto base = color & ~(255u << (8 * i));
        color = base | (Color(v) << (8 * i));
        ui.semantics.back().value = std::to_string(v);
        ui.text({p.x + 12, line.y, 20, 24}, channel);
        ui.text({p.x + 190, line.y, 34, 24}, std::to_string(v));
        auto high = base | (255u << (8 * i));
        ui.draw->AddRectFilledMultiColor({line.x, line.y + 9}, {line.x + line.w, line.y + 15},
                                         base, high, high, base);
        Rect handle{line.x + line.w * v / 255 - 6, line.y + 4, 12, 16};
        ui.fill(handle, rgb(0xffffff), 6);
        ui.outline(handle, rgb(0, 60), 6);
      }
    }
  }
  ImGui::PopID();
  return old != color;
}

bool combo(Context &ui, const char *id, Rect r, std::string &value,
           const std::vector<std::string> &choices) {
  ImGui::PushID(id);
  float s = r.h / 24;
  auto bg = rgb(ui.theme.dark ? 0x251e1e : 0xffffff);
  Rect edit{r.x, r.y, r.w - 28 * s, r.h};
  bool changed = field(ui, "entry", edit, value);
  ui.fill({edit.max().x - 7 * s, r.y - 1, 35 * s + 1, r.h + 2},
          rgb(ui.theme.dark ? 0x2c2c2c : 0xe3e3e3), 7 * s);
  ui.fill({edit.max().x - 7 * s, r.y, 35 * s, r.h}, bg, 6 * s);
  ui.fill({edit.max().x - 7 * s, r.y, 10 * s, r.h}, bg);
  Rect trigger{edit.max().x, r.y + 2 * s, 24 * s, r.h - 5 * s};
  auto h = ui.hit("options", trigger, "combobox", id);
  ui.fill(trigger, h.down ? ui.theme.face() : rgb(ui.theme.dark ? 0x363030 : 0xebebeb), 5 * s);
  chevron(ui, {trigger.x + 12 * s, r.y + 12 * s}, 3 * s, 3 * s, ui.theme.ink(), 1.5f * s);
  if (h.clicked && !choices.empty())
    ImGui::OpenPopup("panel");
  {
    const int count = int(choices.size()), visible = std::min(8, count);
    Panel panel(ui, r, r.w, visible * 25 + 10);
    if (panel.saved) {
      auto store = ImGui::GetStateStorage();
      auto first = ImGui::GetID("first");
      int start =
          std::clamp(store->GetInt(first) - int(ImGui::GetIO().MouseWheel), 0, count - visible);
      store->SetInt(first, start);
      for (int i = start; i < start + visible; i++) {
        ImGui::PushID(i);
        Rect row{panel.bounds.x + 5, panel.bounds.y + 5 + (i - start) * 25, r.w - 10, 25};
        auto item = ui.hit("choice", row, "option", choices[i].c_str());
        bool over = item.over || (item.focus && ImGui::GetIO().NavVisible);
        if (over)
          ui.fill(row, ui.theme.accent, 6);
        if (value == choices[i])
          ui.draw->AddCircleFilled({row.x + 8, row.y + 12}, 2,
                                   over ? rgb(0xffffff) : ui.theme.ink());
        ui.text({row.x + 16, row.y, row.w - 20, row.h}, choices[i], 13,
                over ? rgb(0xffffff) : ui.theme.ink());
        if (item.clicked) {
          changed |= value != choices[i];
          value = choices[i];
          ImGui::CloseCurrentPopup();
        }
        ImGui::PopID();
      }
    }
  }
  ImGui::PopID();
  return changed;
}
} // namespace MacUI
