#include "thumb.hpp"
#include <imgui_internal.h> // Consume keys before keyboard focus moves.
#include <algorithm>
#include <cmath>
#include <limits>
#include <macui/geometry.hpp>
#include <macui/selection.hpp>
#include <numbers>

namespace MacUI {
namespace {
Color selectionColor(const Context &ui) {
  // The sampled accent differs slightly between the body and progress track.
  return ui.theme.accent == rgb(0xf74f9e) ? rgb(0xf14d9a) : ui.theme.accent;
}

void roundedStroke(ImDrawList *draw, ImVec2 a, ImVec2 b, Color color, float width) {
  const float dx = b.x - a.x, dy = b.y - a.y;
  const float len = std::hypot(dx, dy);
  if (len <= 0)
    return;

  draw->AddLine({a.x - .5f, a.y - .5f}, {b.x - .5f, b.y - .5f}, color, width);
  // Half-circle caps avoid relying on a texture atlas for symbols.
  for (int i : {-1, 1}) {
    const auto p = i < 0 ? a : b;
    draw->AddCircleFilled(p, width * .5f, color, 12);
  }
}

void shadow(Context &ui, ImVec2 p, float unit, float lift) {
  // Provisional reuse of the measured switch thumb shadow profile.
  for (int i = 0; i < std::lround(15 * (1 - lift)); ++i) {
    const float level = std::sqrt(-2 * std::log((i + .5f) / 15)) * unit;
    ui.draw->AddEllipseFilled({p.x, p.y + 2.854f * unit}, {13.785f * level, 11.977f * level},
                              rgb(0, 1));
  }
}

float normalized(float x) { return std::isfinite(x) ? std::clamp(x, 0.f, 1.f) : 0.f; }
} // namespace

bool check(Context &ui, const char *id, Rect r, const char *label, int &state, bool radio) {
  auto hit = ui.hit(id, r, radio ? "radio" : "checkbox", label);
  int old = state;
  if (hit.clicked)
    state = radio ? 1 : (state == 1 ? 0 : 1);
  ui.semantics.back().value = state == 1 ? "on" : state == 2 ? "mixed" : "off";
  float u = std::min(r.h, r.w) / 16;
  const Rect mark{r.x, r.y + (r.h - 16 * u) / 2, 16 * u, 16 * u};
  const ImVec2 middle{mark.x + 8 * u, mark.y + 8 * u};
  const Color color = state ? selectionColor(ui) : rgb(ui.theme.dark ? 0x575757 : 0xd7d7d7);
  auto body = [&](Color c) {
    if (radio)
      ui.draw->AddCircleFilled(middle, 8 * u, c, 24);
    else
      bezel(ui.draw, mark, c);
  };
  body(color);
  if (hit.down)
    body(rgb(0, 26));
  const Color white = rgb(0xffffff);
  if (state == 2 && !radio)
    ui.fill({mark.x + 4.5f * u, mark.y + 7 * u, 7 * u, 2 * u}, white, u);
  else if (state) {
    if (radio)
      ui.draw->AddCircleFilled(middle, 2.5f * u, white, 20);
    else {
      const ImVec2 a{mark.x + 4 * u, mark.y + 8.7f * u},
          b{mark.x + 6.9f * u, mark.y + 11.8f * u}, c{mark.x + 11.8f * u, mark.y + 4.7f * u};
      roundedStroke(ui.draw, a, b, white, 2.1f * u);
      roundedStroke(ui.draw, b, c, white, 2.1f * u);
    }
  }
  if (ui.disabled)
    body(rgb(ui.theme.dark ? 0x222222 : 0xeeeeee, 142));
  if (ui.theme.contrast)
    ui.outline(mark, ui.theme.ink(), radio ? 8 * u : 4 * u);
  const float start = 16 * u + std::round(6 * u);
  if (label && *label && r.w > start)
    ui.text({r.x + start, r.y, r.w - start, r.h}, label,
            r.h <= 12   ? 9
            : r.h <= 14 ? 11
                        : 13,
            ui.disabled ? rgb(ui.theme.dark ? 0x777777 : 0xb0b0b0) : ui.theme.ink());
  return old != state;
}

bool slider(Context &ui, const char *id, Rect r, float &value) {
  auto hit = ui.hit(id, r, "slider");
  float old = value, v = normalized(value);
  const float hw = std::min(r.w * .5f, r.h * .625f);
  float lift = detail::lift(ui, id, hit, Thumb::Slider);
  const float heldWidth = r.w > 2.5f * hw ? 2.5f * hw : 2 * hw;
  const float range = r.w - heldWidth, y = r.y + r.h * .5f, start = r.x + heldWidth * .5f;
  if (!ui.disabled) {
    if (((hit.down && ImGui::IsMouseDown(0)) ||
         (ImGui::IsItemDeactivated() && ImGui::IsMouseReleased(0))) &&
        range > 0) {
      const float x = ImGui::GetMousePos().x;
      auto *store = ImGui::GetStateStorage();
      if (ImGui::IsItemActivated()) {
        const float rest = r.x + hw + v * (r.w - 2 * hw);
        float offset = x - (start + v * range);
        store->SetFloat(hit.id, std::abs(x - rest) <= hw ? offset : 0);
      }
      v = x <= r.x         ? 0.f
          : x >= r.max().x ? 1.f
                           : normalized((x - start - store->GetFloat(hit.id)) / range);
    }
    if (hit.focus) {
      for (auto key : {ImGuiKey_Home, ImGuiKey_End, ImGuiKey_UpArrow, ImGuiKey_DownArrow,
                       ImGuiKey_LeftArrow, ImGuiKey_RightArrow})
        if (ImGui::IsKeyPressed(key))
          ImGui::NavMoveRequestCancel();
      if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow) || ImGui::IsKeyPressed(ImGuiKey_DownArrow))
        v -= .01f;
      if (ImGui::IsKeyPressed(ImGuiKey_RightArrow) || ImGui::IsKeyPressed(ImGuiKey_UpArrow))
        v += .01f;
      if (ImGui::IsKeyPressed(ImGuiKey_Home))
        v = 0;
      if (ImGui::IsKeyPressed(ImGuiKey_End))
        v = 1;
    }
    value = v = normalized(v);
  }
  ui.semantics.back().value = std::to_string(std::lround(v * 100)) + "%";
  const float x = r.x + hw + v * (r.w - 2 * hw), thickness = r.h >= 16 ? 6 : 4;
  Rect track{r.x, y - thickness / 2, r.w, thickness};
  // Native registration bars pass through the unfilled part of the rail.
  // At 1x its dark endpoints map 32 -> 54 and 223 -> 226.
  auto rail = ui.theme.opaque ? rgb(ui.theme.dark ? 0x414142 : 0xd7d7d7)
                              : rgb(ui.theme.dark ? 0xffffff : 0, 25);
  auto active =
      ui.theme.dark && ui.theme.accent == rgb(0xf74f9e) ? rgb(0xf854a0) : selectionColor(ui);
  // Measured sRGB system blue on the regular 25F84 rail.
  if (ui.theme.accent == rgb(0x007aff))
    active = rgb(ui.theme.dark ? 0x067dff : 0x0077f9);
  if (lift)
    active = detail::mixColor(active, rgb(ui.theme.dark ? 0xffffff : 0), .1f * lift);
  ui.fill(track, rail, thickness / 2);
  if (ui.disabled)
    active = rgb(ui.theme.dark ? 0x666666 : 0xd2d2d2);
  const float fill = detail::fillSlider(ui, track, x, v, active);
  float w = std::lerp(hw * 2, heldWidth, lift), height = r.h * (1 + .25f * lift);
  // The odd 25 px held width places its center at a half pixel at 1x.
  float scale = ImGui::GetIO().DisplayFramebufferScale.x;
  float left = std::round((x - heldWidth / 2) * scale) / scale;
  Rect thumb{std::lerp(x - hw, left, lift), y - height / 2, w, height};
  shadow(ui, {x, y}, r.h / 16, lift);
  const auto rest = rgb(ui.theme.dark && !ui.disabled ? 0xe0e0e0 : 0xffffff);
  detail::drawThumb(ui, Thumb::Slider, thumb, rest, lift, x, track, fill, active);
  return old != value;
}

bool stepper(Context &ui, const char *id, Rect r, int &value) {
  const int old = value;
  const float sx = r.w / 20, sy = r.h / 26;
  bezel(ui.draw, r, ui.theme.face());
  ui.fill({r.x + 3 * sx, r.y + 13 * sy, 14 * sx, sy}, rgb(ui.theme.dark ? 0x666666 : 0xc6c6c6));
  ImGui::PushID(id);
  for (int dir : {1, -1}) {
    bool top = dir > 0;
    Rect region{r.x, r.y + (top ? 0 : 13 * sy), r.w, 13 * sy};
    auto hit = ui.hit(top ? "increment" : "decrement", region, "button",
                      top ? "Increase" : "Decrease");
    if (hit.down)
      ui.fill(region, rgb(0, 26), 4 * sx);
    if (hit.focus && !ui.disabled) {
      if (ImGui::IsKeyPressed(ImGuiKey_UpArrow) || ImGui::IsKeyPressed(ImGuiKey_DownArrow))
        ImGui::NavMoveRequestCancel();
      if (ImGui::IsKeyPressed(ImGuiKey_UpArrow) && value < std::numeric_limits<int>::max())
        ++value;
      if (ImGui::IsKeyPressed(ImGuiKey_DownArrow) && value > std::numeric_limits<int>::min())
        --value;
    }
    bool activate = hit.down && hit.over && ImGui::IsMouseClicked(0, true);
    if (hit.clicked && !ImGui::IsMouseReleased(0))
      activate = true;
    if (activate && !ui.disabled &&
        (top ? value < std::numeric_limits<int>::max()
             : value > std::numeric_limits<int>::min()))
      value += dir;
    ui.semantics.back().value = std::to_string(value);
    // In 25F84 the disabled and enabled light steppers had identical rasters.
    auto ink = ui.theme.ink();
    ImVec2 tip{r.x + 9.65f * sx, r.y + (top ? 4.4f : 21.7f) * sy};
    for (int side : {-1, 1})
      roundedStroke(ui.draw, tip, {tip.x + side * 4.65f * sx, tip.y + dir * 4.65f * sy}, ink,
                    1.8f * sx);
  }
  ImGui::PopID();
  if (ui.theme.contrast)
    ui.outline(r, ui.theme.ink(), 6 * sx);
  return old != value;
}

bool segments(Context &ui, const char *id, Rect r, const std::vector<std::string> &labels,
              int &index) {
  if (labels.empty())
    return false;
  const int old = index, count = static_cast<int>(labels.size());
  index = std::clamp(index, 0, count - 1);
  const float size = 13;
  auto width = [&](const std::string &s) {
    return ImGui::GetFont()->CalcTextSizeA(14, 1e6f, 0, s.c_str()).x;
  };
  float total = 0;
  for (const auto &label : labels)
    total += width(label);
  // Outer segments receive a larger end inset than interior segments.
  // The 148 pt regular probe allocates 46, 45 and 57 pt.
  float endInset = std::clamp((r.w - total) * .5f, 0.f, 3.f);
  float extra = std::max(0.f, (r.w - total - 2 * endInset) / count);
  const float stretch = total > r.w ? r.w / total : 1;
  float x = r.x;
  bezel(ui.draw, r, ui.theme.face());
  struct Cell {
    Rect region;
    int index;
    bool pressed;
    size_t semantic;
  };
  std::vector<Cell> cells;
  cells.reserve(count);
  ImGui::PushID(id);
  for (int i = 0; i < count; i++) {
    const auto &label = labels[i];
    float end = i == count - 1
                    ? r.x + r.w
                    : x + std::round(extra + width(label) * stretch + (i == 0 ? endInset : 0));
    Rect region{x, r.y, end - x, r.h};
    x = end;
    if (region.w <= 0)
      continue;
    ImGui::PushID(i);
    auto h = ui.hit("choice", region, "radio", label.c_str());
    if (h.clicked)
      index = i;
    cells.push_back({region, i, h.down, ui.semantics.size() - 1});
    ImGui::PopID();
  }
  ImGui::PopID();
  for (auto [region, i, pressed, semantic] : cells) {
    const bool selected = i == index;
    ui.semantics[semantic].value = selected ? "selected" : "";
    if (selected)
      bezel(ui.draw, region, selectionColor(ui));
    if (pressed)
      bezel(ui.draw, region, rgb(0, 26));
    ui.text(region, labels[i], size, selected ? rgb(0xffffff) : ui.theme.ink(), true);
  }
  if (ui.disabled)
    bezel(ui.draw, r, rgb(ui.theme.dark ? 0x222222 : 0xdcdcdc, 142));
  if (ui.theme.contrast)
    ui.outline(r, ui.theme.ink(), 6);
  return old != index;
}

void progress(Context &ui, Rect r, float value) {
  const float v = normalized(value);
  const float h = std::min(r.h, r.h <= 12 ? 6.f : 8.f);
  Rect bar{r.x, r.y + (r.h - h) * .5f, r.w, h};
  ui.fill(bar, rgb(ui.theme.dark ? 0x494949 : 0xe0e0e0), h / 2);
  ui.fill({bar.x + h * .5f, bar.y + h - 1, std::max(0.f, r.w - h), 1},
          rgb(ui.theme.dark ? 0x414141 : 0xd8d8d8));
  auto c = ui.theme.accent;
  ui.fill({bar.x, bar.y, r.w * v, h}, c, h / 2);
  if (ui.theme.contrast)
    ui.outline(bar, ui.theme.ink(), h / 2);
  ui.semantics.push_back({"progressbar", "Progress", std::to_string(std::lround(v * 100)) + "%",
                          r, false, ui.disabled});
}

void spinner(Context &ui, Rect r) {

  const float unit = std::min(r.w, r.h) / 32;
  const ImVec2 center{r.x + r.w / 2, r.y + r.h / 2};
  // Fitted periodic ramps from 81 ScreenCaptureKit frames, 25F84.
  // Phase origin is local. No synchronization with the native process.
  const double phase = ui.theme.reduceMotion ? 0. : ui.time / .7987587;
  for (int i = 0; i < 8; i++) {
    float a = (i - 2) * std::numbers::pi_v<float> / 4;
    float x = std::cos(a) * unit, y = std::sin(a) * unit;
    double cycle = phase - i / 8.;
    cycle -= std::floor(cycle);
    const double ramp = std::min(cycle / .87505, (1 - cycle) / .12495);
    int l = static_cast<int>(std::round(101.64 + ramp * (223.01 - 101.64)));
    if (ui.theme.dark)
      l = 255 - l;
    roundedStroke(ui.draw, {center.x + x * 8, center.y + y * 8},
                  {center.x + x * 14, center.y + y * 14}, IM_COL32(l, l, l, 255), 4 * unit);
  }
  ui.semantics.push_back({"progressbar", "Activity", "indeterminate", r, false, ui.disabled});
}
} // namespace MacUI

void MacUI::level(Context &ui, Rect r, float fraction) {
  r.h = std::max(1.f, r.h - 2);
  ui.fill(r, rgb(ui.theme.dark ? 0x48484a : 0xdddddd), 2);
  ui.outline(r, rgb(0xc0c0c0), 2);
  float amount = std::clamp(fraction, 0.f, 1.f);
  r.w *= amount;
  if (r.w > 0) {
    ui.fill(r, rgb(0x34c759), 2);
    ui.outline(r, rgb(0x2dad4d), 2);
  }
  ui.semantics.push_back({"meter", "Capacity", std::to_string(amount), r, false, ui.disabled});
}
