#include <macui/icons.hpp>
#include <macui/sidebar.hpp>
#include <macui/geometry.hpp>
#include <algorithm>
#include <cmath>

namespace MacUI {
namespace {
// Leave room for the 3 pt splitter overlap and 2 pt focus outline.
constexpr float minToggleInset = 5;
}
void Sidebar::advance(double now, bool snap) {
  if (!started || snap) {
    started = true;
    target = expanded;
    position = start = target;
    velocity = startVelocity = 0;
    origin = now;
    return;
  }
  // Shared time handle and duration from tools/parameter-fitting/sidebar.py.
  // Solve the time component before evaluating position. Start velocity
  // contributes a Hermite term for interruption without a position jump.
  constexpr double duration = .2487147132, a = .4151442427;
  const double elapsed = std::clamp((now - origin) / duration, 0., 1.);
  double t = elapsed;
  auto slope = [](double h) { return 6 * h + 3 * a * (1 - 6 * h); };
  for (int i = 0; i < 6; i++) {
    double h = t * (1 - t);
    t -= (t * t * (3 - 2 * t) + 3 * a * h * (1 - 2 * t) - elapsed) / slope(h);
  }
  double d = double(target) - start, tangent = 3 * a * duration * startVelocity;
  position = start + d * t * t * (3 - 2 * t) + tangent * t * (1 - t) * (1 - t);
  velocity =
      (6 * d * t * (1 - t) + tangent * (1 - t) * (1 - 3 * t)) / (duration * slope(t * (1 - t)));
  if (position < 0 || position > 1 || elapsed == 1) {
    position = elapsed == 1 ? double(target) : std::clamp(position, 0., 1.);
    velocity = 0;
  }
  if (expanded != target) {
    target = expanded;
    start = position;
    startVelocity = velocity;
    origin = now + (velocity == 0 && target ? .0255083209 : 0.);
  }
}

SidebarLayout Sidebar::layout(Context &u, const char *id, Rect b) {
  ImGui::PushID(id);
  const float maxWidth = std::max(0.f, std::min(maximum, b.w - minimumDetail));
  const float minWidth = std::min(maxWidth, std::max(0.f, minimum));
  const float inset = 8;
  auto split = [&] { return std::clamp(width, minWidth, maxWidth); };
  auto measure = [&] {
    float full = split(), visible = std::round(full * float(position));
    float edge = b.x + visible;
    // Keep the slide a translation. Never compress labels into a shrinking pane.
    Rect pane{edge - full + inset, b.y + inset, std::max(0.f, full - inset),
              std::max(0.f, b.h - inset * 2)};
    Rect detail{edge, b.y, b.w - visible, b.h};
    // Match the top gap in compact headers. Lower placements retain the
    // standard 12 pt trailing inset.
    const float trailing = std::clamp(toggleOrigin.y - inset, minToggleInset, 12.f);
    Rect toggle{b.x + toggleOrigin.x, b.y + toggleOrigin.y, 34, 28};
    toggle.x = std::max(toggle.x, edge - trailing - toggle.w);
    return SidebarLayout{pane, detail, toggle, float(position)};
  };
  if (shortcut && !u.disabled && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup) &&
      ImGui::IsKeyChordPressed(shortcut))
    expanded = !expanded;
  advance(u.time, u.theme.reduceMotion);
  if (trailingOverlay) {
    const float full = split();
    const float left = b.max().x - std::round(full * float(position));
    ImGui::PopID();
    return {{left, b.y, full, b.h}, b, {}, float(position)};
  }
  auto r = measure();
  splitter = 0;
  toggleHit = u.hit("toggle", r.toggle, "button", expanded ? "Hide sidebar" : "Show sidebar");
  if (toggleHit.clicked) {
    expanded = !expanded;
    advance(u.time, u.theme.reduceMotion);
    r = measure();
  }
  u.semantics.back().value = expanded ? "expanded" : "collapsed";
  if (expanded && position == 1 && r.pane.w > 0 && r.pane.h > 0) {
    Rect handle{r.detail.x - 3, r.pane.y, 7, r.pane.h};
    auto hit = u.hit("resize", handle, "splitter", "Sidebar width");
    splitter = hit.id;
    if (hit.down || hit.over)
      ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    if (hit.down) {
      float pointer = ImGui::GetIO().MousePos.x;
      if (!dragging)
        grab = pointer - r.detail.x;
      width = std::clamp(pointer - b.x - grab, minWidth, maxWidth);
    }
    dragging = hit.down;
    if (hit.focus && !u.disabled) {
      int step = int(ImGui::IsKeyPressed(ImGuiKey_RightArrow)) -
                 int(ImGui::IsKeyPressed(ImGuiKey_LeftArrow));
      if (step)
        width = std::clamp(split() + 5 * step, minWidth, maxWidth);
    }
    r = measure();
  } else
    dragging = false;
  ImGui::PopID();
  return r;
}

void Sidebar::draw(Context &u, const char *id, const SidebarLayout &r,
                   const std::function<void(Rect)> &navigation, float detailInset) {
  ImGui::PushID(id);
  auto p = r.pane;
  if (trailingOverlay)
    ImGui::PushClipRect(r.detail.min(), r.detail.max(), true);
  if (r.fraction > 0 && p.w > 0 && p.h > 0) {
    Glass material{p.x, p.y, p.w, p.h, trailingOverlay ? 26.f : 18.442f};
    material.trailingSidebar = trailingOverlay;
    material.sidebar = true;
    if (extendBackground && !u.theme.opaque) {
      material.mirrorX = trailingOverlay ? p.x : r.detail.x + detailInset;
      material.blur = 32;
      material.saturation = 1;
    }
    u.glass(material);
    if (u.theme.contrast) {
      if (trailingOverlay)
        u.draw->AddLine(p.min(), {p.x, p.max().y}, u.theme.ink(), 2);
      else
        u.outline(p, u.theme.ink(), 17);
    }
    ImGui::PushClipRect(p.min(), p.max(), true);
    bool disabled = u.disabled;
    u.disabled |= !expanded;
    navigation(p);
    u.disabled = disabled;
    ImGui::PopClipRect();
  }
  if (trailingOverlay) {
    ImGui::PopClipRect();
    ImGui::PopID();
    return;
  }
  auto button = r.toggle;
  // Float the toggle as soon as the receding rim reaches its hit area.
  if (r.fraction == 0 || button.max().x + minToggleInset > p.max().x) {
    Glass plate{button.x - 3, button.y - 4, 40, 36, 18};
    plate.capsule = true;
    plate.lens = plate.radius;
    plate.press = u.animate(ImGui::GetID("plate"), toggleHit.down);
    u.glass(plate);
  }
  u.onGlass(toggleHit.id);
  u.onGlass(splitter);
  if (toggleHit.over || toggleHit.down)
    u.fill(button, rgb(u.theme.dark ? 0xffffff : 0, toggleHit.down ? 44 : 20), 8);
  if (toggleHit.focus && ImGui::GetIO().NavVisible)
    u.outline(button.inset(-2), u.theme.accent, 9, 2);
  icons().draw(u, "sidebar.squares.left", {button.x + 6, button.y + 3, 22, 22},
               u.disabled ? u.theme.muted() : u.theme.ink());
  if (toggleHit.over)
    tooltip(u, button, expanded ? "Hide sidebar" : "Show sidebar");
  ImGui::PopID();
}

bool sidebarItem(Context &u, const char *id, Rect r, const std::string &title, bool selected,
                 const std::function<void(ImVec2, Color)> &icon) {
  auto h = u.hit(id, r, "navigation", title.c_str());
  u.semantics.back().value = selected ? "selected" : "";
  if (selected) {
    Color accent = u.theme.accent;
    if (accent == rgb(0xf74f9e))
      accent = rgb(u.theme.dark ? 0xff5eac : 0xf54d9c);
    superellipse(u.draw, r, accent, 9.489f, 2.25176);
  }
  if (h.down || (h.over && !selected))
    u.fill(r, rgb(u.theme.dark ? 0xffffff : 0, h.down ? 38 : 16), 8);
  auto ink = selected ? rgb(0xffffff) : u.theme.ink();
  float pad = 6;
  if (icon) {
    icon({r.x + 18, r.y + r.h / 2}, selected ? ink : u.theme.accent);
    pad = 36;
  }
  u.text({r.x + pad, r.y, r.w - pad - 4, r.h}, title, 13, ink);
  return h.clicked;
}
} // namespace MacUI
