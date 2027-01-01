#include <macui/ui.hpp>
#include <imgui_internal.h>
#include <algorithm>
#include <cmath>

namespace MacUI {
namespace {
// Match material.frag in logical points. Only the solid silhouette intercepts
// input. A shadow, reflected light or the soft tail of a scroll edge doesn't.
float distance(const Glass &g, ImVec2 p, Rect r, float radius, bool fallback) {
  const float w = r.w * .5f, h = r.h * .5f;
  const float x = std::abs(p.x - r.x - w) - w, y = std::abs(p.y - r.y - h) - h;
  if (w <= 0 || h <= 0)
    return INFINITY;
  if (!fallback && g.media && g.mediaTone == Glass::MediaTone::Panel && w > h) {
    float rx = std::min(w, 1.27014f * h);
    return h * (std::pow(std::pow(std::max(0.f, 1 + x / rx), 2.39159f) +
                             std::pow(std::max(0.f, 1 + y / h), 2.39159f),
                         1 / 2.39159f) -
                1);
  }
  const bool capsule = g.capsule || g.thumb != Thumb::None;
  const bool circular = capsule || (fallback && !g.dialog);
  float rad = std::clamp(radius * ((g.sidebar || g.dialog || circular) ? 1.f : 1.2464f), 0.f,
                         std::min(w, h));
  if (capsule)
    rad = std::min(w, h);
  if (g.trailingSidebar && p.x < r.x + w && !fallback)
    rad = 0;
  if (std::min(x, y) <= -rad)
    return std::max(x, y);
  if (circular)
    return std::hypot(x + rad, y + rad) - rad;
  const float n = g.dialog ? (g.dark ? 2.94154f : 3.32357f) : (g.sidebar ? 2.1785f : 2.645f);
  return std::pow(std::pow(x + rad, n) + std::pow(y + rad, n), 1 / n) - rad;
}

bool covers(const Glass &g, ImVec2 p, bool fallback) {
  float d = distance(g, p, {g.x, g.y, g.w, g.h}, g.radius, fallback);
  if (d <= 0)
    return true;
  if (g.arrow.depth) {
    float base = g.arrow.depth > 0 ? g.y : g.y + g.h;
    float t = (base - p.y) / g.arrow.depth;
    return t >= 0 && t <= 1 &&
           std::abs(p.x - std::lerp(g.arrow.base, g.arrow.tip, t)) <=
               g.arrow.halfWidth * (1 - t);
  }
  if (g.w2 <= 0 || g.h2 <= 0)
    return false;
  float b = distance(g, p, {g.x2, g.y2, g.w2, g.h2}, g.radius2, fallback);
  if (b <= 0)
    return true;
  if (fallback || g.merge <= 0)
    return false;
  float k = std::max(0.f, g.merge - std::abs(d - b));
  return std::min(d, b) <= k * k / (4 * g.merge);
}
} // namespace

// Input arrives against the last displayed frame. A later InvisibleButton
// cannot undo an earlier click, so resolve occlusion before the first item.
void Context::advanceInput(bool consecutive) {
  front.clear();
  if (consecutive && !surfaces.empty() && ImGui::IsMousePosValid()) {
    ImVec2 p = ImGui::GetMousePos();
    for (size_t i = surfaces.size(); i > 0; --i) {
      auto &s = surfaces[i - 1];
      if (!front.contains(s.window) && ImRect(s.lo, s.hi).Contains(p) &&
          covers(s.shape, p, s.fallback))
        front.emplace(s.window, i);
    }
  }
  previous.swap(targets);
  surfaces.clear();
  targets.clear();
}

bool Context::pointerAvailable(const char *id) {
  auto key = ImGui::GetID(id);
  const auto window = ImGui::GetCurrentWindow()->ID;
  auto target = targets.try_emplace(key, Target{window, surfaces.size()}).first;
  auto top = front.find(window);
  if (top == front.end())
    return true;
  // A newly visible row may not have had a hit ID in the last frame.
  // In that case use the layer at which it first registers this frame.
  auto old = previous.find(key);
  auto layer = old != previous.end() && old->second.window == window ? old->second.layer
                                                                     : target->second.layer;
  return layer >= top->second;
}

void Context::onGlass(ImGuiID id) {
  auto it = targets.find(id);
  if (it != targets.end())
    it->second.layer = surfaces.size();
}

void Context::glassBarrier(Glass g, bool fallback) {
  if (g.dialogFade > 0 || g.w <= 0 || g.h <= 0)
    return;
  if (g.scrollEdge) {
    g.h -= 28;
    if (g.bottomEdge)
      g.y += 28;
    if (g.h <= 0)
      return;
  }
  g.dark = theme.dark;
  surfaces.push_back({ImGui::GetCurrentWindow()->ID, draw->GetClipRectMin(),
                      draw->GetClipRectMax(), g, fallback});
}
} // namespace MacUI
