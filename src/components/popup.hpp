#pragma once
#include <macui/ui.hpp>
#include <algorithm>

namespace MacUI::detail {
// All placement happens in logical points. WorkPos is independent of the
// triggering control's clip (e.g. an item inside a scrolled list).
inline Rect popupArea() {
  const auto *v = ImGui::GetMainViewport();
  Rect work{v->WorkPos.x, v->WorkPos.y, v->WorkSize.x, v->WorkSize.y};
  // Leave room for the 12 pt selection-menu shadow. Preserve space for
  // one row when the host is unusually small.
  return work.inset(std::clamp((std::min(work.w, work.h) - 40) * .5f, 0.f, 12.f));
}
inline Rect fit(Rect area, Rect r) {
  r.w = std::clamp(r.w, 0.f, area.w);
  r.h = std::clamp(r.h, 0.f, area.h);
  r.x = std::clamp(r.x, area.x, area.x + (area.w - r.w));
  r.y = std::clamp(r.y, area.y, area.y + (area.h - r.h));
  return r;
}
// Prefer the forward direction when the surface fits. Otherwise use the
// side with more space, then slide along the work area if neither fits.
inline bool useOppositeSide(float forward, float backward, float extent) {
  return forward < extent && backward > forward;
}
inline Rect dropdown(Rect area, Rect anchor, ImVec2 size, float gap = 4) {
  float below = anchor.max().y + gap, above = anchor.y - gap;
  bool up = useOppositeSide(area.max().y - below, above - area.y, size.y);
  return fit(area, {anchor.x, up ? above - size.y : below, size.x, size.y});
}
inline Rect beside(Rect area, Rect row, ImVec2 size, bool preferLeft = false) {
  float right = area.max().x - row.max().x, left = row.x - area.x;
  bool flip =
      preferLeft ? !useOppositeSide(left, right, size.x) : useOppositeSide(right, left, size.x);
  return fit(area, {flip ? row.x - size.x : row.max().x, row.y, size.x, size.y});
}
inline Rect atPointer(Rect area, ImVec2 p, ImVec2 size) {
  auto panel = dropdown(area, {p.x, p.y, 0, 0}, size, 0);
  panel.x = beside(area, {p.x, p.y, 0, 0}, size).x;
  return panel;
}

struct Bubble {
  Rect body;
  float tip, base, halfWidth, depth;
  bool above;
};
inline Bubble bubble(Rect area, Rect anchor, ImVec2 size) {
  const float depth = std::min(12.f, area.h * .25f);
  float below = anchor.max().y, above = anchor.y;
  bool up = useOppositeSide(area.max().y - below, above - area.y, size.y + depth);
  float center = anchor.x + anchor.w * .5f;
  Rect space = area;
  space.h -= depth;
  if (!up)
    space.y += depth;
  auto body = fit(space, {center - size.x * .5f, up ? above - depth - size.y : below + depth,
                          size.x, size.y});
  const float inset = std::min(20.f + 13.f, body.w * .5f); // corner radius + arrow half-width
  const float base = std::clamp(center, body.x + inset, body.x + (body.w - inset));
  return {body,  std::clamp(center, area.x, area.max().x),
          base,  std::min(13.f, body.w * .25f),
          depth, up};
}

// Keep the popup window, its material, row hit targets and scroll viewport
// in sync. Dear ImGui supplies wheel and keyboard scrolling, never the skin.
class Popup {
  Context &ui;
  ImDrawList *saved = nullptr;

public:
  Rect bounds{};
  float top{};
  Popup(Context &ctx, const char *id, Rect panel, float contentHeight, bool opening,
        float radius, float initialScroll = 0, bool mediaMenu = false)
      : ui(ctx) {
    if (!ImGui::IsPopupOpen(id) || panel.w <= 0 || panel.h <= 0)
      return;
    ImGui::SetNextWindowPos(panel.min());
    ImGui::SetNextWindowSize({panel.w, panel.h});
    ImGui::SetNextWindowContentSize(
        {1, std::max(1.f, contentHeight - 2 * ImGui::GetStyle().WindowPadding.y)});
    if (opening || contentHeight <= panel.h)
      ImGui::SetNextWindowScroll({0, initialScroll});
    if (!ImGui::BeginPopup(id, ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoDecoration |
                                   ImGuiWindowFlags_NoMove))
      return;
    saved = ui.draw;
    ui.draw = ImGui::GetWindowDrawList();
    auto p = ImGui::GetWindowPos();
    bounds = {p.x, p.y, panel.w, panel.h};
    ui.draw->PushClipRectFullScreen();
    if (ui.glassCallback && !ui.theme.opaque) {
      Glass glass{p.x, p.y, panel.w, panel.h, radius};
      if (mediaMenu) {
        glass.media = true;
        glass.mediaTone = Glass::MediaTone::Menu;
        glass.tint[3] = 1;
        glass.lens = radius;
        glass.blur = 8;
      }
      ui.glass(glass);
    } else if (mediaMenu) {
      ui.fill(bounds, rgb(0x151515), radius);
      ui.outline(bounds, rgb(0x5e5e5e), radius);
    } else {
      for (int i = 12; i > 0; --i)
        ui.fill(bounds.inset(-i), rgb(0, 3), radius + i);
      ui.fill(bounds, rgb(ui.theme.dark ? 0x333335 : 0xf7f7f7), radius);
    }
    top = p.y - ImGui::GetScrollY();
    ImGui::PushClipRect(bounds.min(), bounds.max(), false);
  }
  Popup(const Popup &) = delete;
  Popup &operator=(const Popup &) = delete;
  explicit operator bool() const { return saved != nullptr; }
  ~Popup() {
    if (!saved)
      return;
    if (float limit = ImGui::GetScrollMaxY(); limit > 0 && bounds.h > 20) {
      float track = bounds.h - 16;
      float h = std::min(track, std::max(12.f, track * bounds.h / (bounds.h + limit)));
      ui.fill(
          {bounds.max().x - 5, bounds.y + 8 + (track - h) * ImGui::GetScrollY() / limit, 3, h},
          rgb(ui.theme.dark ? 0xffffff : 0, 90), 1.5f);
    }
    ImGui::PopClipRect();
    ui.draw->PopClipRect();
    ui.draw = saved;
    ImGui::EndPopup();
  }
};
} // namespace MacUI::detail
