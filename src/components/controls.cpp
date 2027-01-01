#include "popup.hpp"
#include "thumb.hpp"
#include <macui/geometry.hpp>
#include <macui/ui.hpp>
#include <algorithm>
namespace MacUI {
bool Context::button(const char *id, Rect r, const std::string &title, Style style) {
  auto h = hit(id, r, "button", title.c_str());
  bool primary = style == Style::Prominent && theme.active;
  // Yellow is the only measured system accent with black action text.
  const auto primaryInk = theme.accent == rgb(0xffc726) ? rgb(0) : rgb(0xffffff);
  float radius = style == Style::Circular ? r.h / 2 : 6 * theme.size;
  if (style == Style::Circular)
    fill(r, theme.face(), radius);
  else if (style != Style::Borderless)
    bezel(draw, r,
          disabled  ? rgb(theme.dark ? 0x303030 : 0xe4e4e4)
          : primary ? theme.accent
                    : theme.face());
  if (h.down)
    bezel(draw, r, rgb(theme.dark ? 0xffffff : 0, 26));
  if (theme.contrast)
    outline(r, theme.ink(), radius);
  text(r, title, 13 * theme.size,
       disabled                     ? rgb(0xa9a9a9)
       : primary                    ? primaryInk
       : style == Style::Borderless ? rgb(0x777777)
                                    : theme.ink(),
       true);
  return h.clicked;
}
bool Context::toggle(const char *id, Rect r, bool &on, ControlSize size) {
  // Layout and activation use the view frame. NSSwitch draws its track
  // centered on that frame even when the visible track overflows it.
  struct Metrics {
    float width, height, thumb, inset;
  };
  constexpr Metrics dimensions[] = {
      {36, 16, 21, 1}, {44, 20, 26, 2}, {54, 24, 32, 2}, {64, 28, 38, 2}, {80, 36, 47, 3}};
  const auto m = dimensions[static_cast<unsigned>(size)];
  float scale = r.h / 24;

  auto h = hit(id, r, "switch");
  const bool old = on;
  const bool release = !disabled && ImGui::IsItemDeactivated() && ImGui::IsMouseReleased(0);
  bool preview = on;
  if (!disabled && ((h.down && ImGui::IsMouseDown(0)) || release)) {
    // A movement across the midpoint previews the other state. Once crossed,
    // dragging back cancels the change. A simple click still toggles either side.
    ImGui::PushID(id);
    auto key = ImGui::GetID("##crossed");
    ImGui::PopID();
    auto &io = ImGui::GetIO();
    auto *store = ImGui::GetStateStorage();
    if (ImGui::IsItemActivated())
      store->SetBool(key, false);
    bool moved = io.MousePos.x != io.MouseClickedPos[0].x;
    bool right = io.MousePos.x >= r.x + r.w * .5f;
    bool crossed = store->GetBool(key) || (moved && right != on);
    store->SetBool(key, crossed);
    if (crossed)
      preview = right;
    if (release)
      on = preview = crossed ? right : (h.clicked ? !on : on);
  } else if (h.clicked) {
    on = preview = !on;
  }
  semantics.back().value = on ? "on" : "off";
  auto t = animate(h.id, preview, 13.578925f, .724469f);
  float lift = detail::lift(*this, id, h, Thumb::Switch);
  float width = r.w + (m.width - 54) * scale, height = m.height * scale;
  r = {r.x + (r.w - width) / 2, r.y + (r.h - height) / 2, width, height};
  float inset = m.inset * scale, thumb = m.thumb * scale;
  float u = r.h / 24;
  Rect knob{r.x + inset + (r.w - thumb - inset * 2) * t, r.y + inset, thumb, r.h - inset * 2};
  // Integrate unit-alpha elliptical contours of the measured shadow.
  for (int j = 0; j < std::lround(15 * (1 - lift)); ++j) {
    float level = std::sqrt(-2 * std::log((j + .5f) / 15)) * u;
    draw->AddEllipseFilled({knob.x + knob.w / 2 - .056f * u, knob.y + knob.h / 2 + 2.854f * u},
                           {13.785f * level, 11.977f * level}, rgb(0, 1));
  }
  Color track =
      theme.accent == rgb(0xf74f9e) ? rgb(theme.dark ? 0xf7549f : 0xf04d99) : theme.accent;
  auto off = rgb(theme.dark ? 0x666668 : 0xd6d6d6);
  auto rail = disabled ? rgb(0xeba6c7) : on ? track : off;
  if (lift) {
    auto active = detail::mixColor(track, rgb(theme.dark ? 0xffffff : 0), .1f);
    auto held = detail::mixColor(rgb(theme.dark ? 0x545456 : 0xc2c2c2), active, t);
    rail = detail::mixColor(rail, held, lift);
    float dx = thumb * (9.f / 32) * lift, dy = knob.h * .25f * lift;
    knob = {knob.x - dx, knob.y - dy, knob.w + 2 * dx, knob.h + 2 * dy};
  }
  fill(r, rail, r.h / 2);
  const auto rest = theme.dark && on ? (theme.accent == rgb(0xf74f9e)
                                            ? rgb(0xfee5f1)
                                            : detail::mixColor(rgb(0xffffff), track, .15f))
                                     : rgb(0xffffff);
  detail::drawThumb(*this, Thumb::Switch, knob, rest, lift, r.x + r.w * .5f, r, r.w, track);
  if (theme.contrast)
    outline(r, theme.ink(), r.h / 2);
  return old != on;
}
bool Context::menu(const char *id, Rect r, const std::vector<std::string> &choices,
                   int &index) {
  if (choices.empty())
    return false;
  index = std::clamp(index, 0, int(choices.size() - 1));
  auto h = hit(id, r, "popup", choices[index].c_str());
  const auto ink = disabled ? rgb(0xa9a9a9) : theme.ink();
  bezel(draw, r, disabled ? rgb(theme.dark ? 0x303030 : 0xe4e4e4) : theme.face());
  if (h.down)
    fill(r, rgb(0, 26), 6);
  text({r.x + 12, r.y, r.w - 34, r.h}, choices[index], 13 * theme.size, ink);
  for (int d : {-1, 1}) {
    // Measured inner endpoints of the regular 25F84 menu mark.
    const float x = r.x + r.w - 13.35f, y = r.y + r.h * .5f + .65f + d * 1.8f;
    const ImVec2 points[] = {{x - 2.8f, y}, {x, y + d * 2.5f}, {x + 2.8f, y}};
    draw->AddPolyline(points, 3, ink, 1.5f, 0);
    for (int i : {0, 2})
      draw->AddCircleFilled(points[i], .75f, ink, 8);
  }
  ImGui::PushID(id);
  if (h.clicked)
    ImGui::OpenPopup("options");
  float height = choices.size() * 26 + 12, idealY = r.y - index * 26 - 6;
  auto panel = detail::fit(detail::popupArea(), {r.x, idealY, std::max(r.w, 165.f), height});
  bool changed = false;
  if (detail::Popup menu{*this, "options", panel, height, h.clicked, 13,
                         std::clamp(panel.y - idealY, 0.f, height - panel.h)}) {
    for (int i = 0; i < choices.size(); ++i) {
      ImGui::PushID(i);
      Rect row{menu.bounds.x + 5, menu.top + 6 + i * 26, std::max(1.f, panel.w - 10), 26};
      auto item = hit("item", row, "menuitem", choices[i].c_str());
      if (i == index)
        ImGui::SetItemDefaultFocus();
      bool light = item.over || (item.focus && ImGui::GetIO().NavVisible);
      if (light)
        fill(row, theme.accent, 7);
      auto color = light ? rgb(0xffffff) : theme.ink();
      if (i == index) {
        draw->AddLine({row.x + 6, row.y + 13}, {row.x + 9, row.y + 16}, color, 1.5);
        draw->AddLine({row.x + 9, row.y + 16}, {row.x + 15, row.y + 9}, color, 1.5);
      }
      text({row.x + 22, row.y, row.w - 25, 26}, choices[i], 13, color);
      if (item.clicked) {
        index = i;
        changed = true;
        ImGui::CloseCurrentPopup();
      }
      ImGui::PopID();
    }
  }
  ImGui::PopID();
  return changed;
}
void Context::popover(Rect r, const std::string &title) {
  popover({r.x + r.w / 2, r.y - 12, 0, 0}, {r.w, r.h}, title);
}
void Context::popover(Rect anchor, ImVec2 size, const std::string &title) {
  const auto b = detail::bubble(detail::popupArea(), anchor, size);
  auto r = b.body;
  if (r.w <= 0 || r.h <= 0)
    return;
  const float y = b.above ? r.max().y : r.y, sign = b.above ? -1.f : 1.f;
  draw->PushClipRectFullScreen();
  Glass panel{r.x, r.y, r.w, r.h, 20};
  panel.arrow = {b.base, b.tip, b.halfWidth, sign * b.depth};
  if (glassCallback && !theme.opaque) {
    panel.shadow = 0; // No exterior shadow in the 25F84 popover captures.
    glass(panel);
  } else {
    glassBarrier(panel);
    for (int i = 0; i < 2; i++) {
      auto c =
          i ? rgb(theme.dark ? 0x252525 : 0xf7f7f7) : rgb(theme.dark ? 0x3d3d3d : 0xffffff);
      fill(r.inset(i), c, 20 - i);
      const float base = y + sign * std::min(r.h, 2.f + i);
      const float half = sign * b.halfWidth;
      draw->AddTriangleFilled({b.base - half, base}, {b.tip, y - sign * (b.depth - i)},
                              {b.base + half, base}, c);
    }
  }
  text(r, title, 13, rgb(theme.dark ? 0xe9e9e9 : 0x454545), true);
  draw->PopClipRect();
}
} // namespace MacUI
