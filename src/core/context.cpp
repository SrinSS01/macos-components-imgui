#include <macui/ui.hpp>
#include <imgui_internal.h> // ItemAdd and ButtonBehavior for preallocated layout slots
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace MacUI {
bool isEmbeddedFont(const ImFont *);
#ifdef MACUI_CORETEXT
bool drawSystemText(const Context &, ImFont *, float, float, ImU32, const char *,
                    const ImVec4 &, bool, bool);
#endif
void Context::startFrame(double seconds, ImDrawCallback glass) {
  glassCallback = glass;
  layoutDraw = nullptr;
  // Multiple windows can share a context. Advance and clear semantics once.
  if (frame == ImGui::GetFrameCount())
    return;
  advanceInput(frame + 1 == ImGui::GetFrameCount());
  frame = ImGui::GetFrameCount();
  delta = generation ? std::max(0., seconds - time) : 0;
  time = seconds;
  ++generation;
  if (generation % 120 == 0)
    std::erase_if(motions, [&](auto &item) { return generation - item.second.seen > 120; });
  semantics.clear();
}
void Context::beginInWindow(ImDrawCallback glass) {
  startFrame(ImGui::GetTime(), glass);
  attached = true;
  draw = layoutDraw = ImGui::GetWindowDrawList();
  origin = ImGui::GetCursorScreenPos();
}
void Context::begin(double seconds, ImDrawCallback glass) {
  startFrame(seconds, glass);
  attached = false;
  origin = {};
  ImGui::SetNextWindowPos({0, 0});
  ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
  ImGui::Begin("##macui", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground |
                   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                   ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBringToFrontOnFocus);
  draw = ImGui::GetWindowDrawList();
  draw->PushClipRectFullScreen();
}
void Context::end() {
  if (!attached) {
    draw->PopClipRect();
    ImGui::End();
  }
  layoutDraw = nullptr;
}
Rect Context::next(float width, float height) {
  const auto p = ImGui::GetCursorScreenPos();
  if (width <= 0)
    width += ImGui::GetContentRegionAvail().x;
  Rect r{p.x, p.y, std::max(1.f, width), std::max(1.f, height)};
  // Reserve once, including for labels and controls with multiple hit regions.
  layoutDraw = draw;
  ImGui::Dummy({r.w, r.h});
  return r;
}
void Context::text(const std::string &label, float size, Color color) {
  auto extent = ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0, label.c_str());
  text(next(std::max(1.f, extent.x + 4), std::max(24.f, extent.y + 4)), label, size, color);
}
bool Context::button(const char *id, const std::string &label, Style style) {
  const auto width =
      ImGui::GetFont()->CalcTextSizeA(13 * theme.size, FLT_MAX, 0, label.c_str()).x;
  // Regular Continue measures 79 x 24 with about 24 points of horizontal insets.
  const float height = 24 * theme.size;
  return button(id, next(style == Style::Circular ? height : std::ceil(width + height), height),
                label, style);
}
Hit Context::hit(const char *id, Rect r, const char *role, const char *label) {
  const bool available = pointerAvailable(id);
  // Clip mouse picking only. Preserve keyboard navigation and an existing
  // drag capture without letting a button release activate through glass.
  if (!available)
    ImGui::PushClipRect({0, 0}, {0, 0}, false);
  ImGui::BeginDisabled(disabled);
  bool c = false;
  if (draw == layoutDraw) {
    // The parent owns layout. Only register input here so sub-controls don't
    // move the cursor or overwrite SameLine's tallest item.
    const ImRect bounds(r.min(), r.max());
    const auto key = ImGui::GetID(id);
    if (ImGui::ItemAdd(bounds, key))
      c = ImGui::ButtonBehavior(bounds, key, nullptr, nullptr);
  } else {
    ImGui::SetCursorScreenPos(r.min());
    c = ImGui::InvisibleButton(id, {r.w, r.h}, ImGuiButtonFlags_EnableNav);
  }
  Hit h{c, ImGui::IsItemHovered(), ImGui::IsItemActive(), ImGui::IsItemFocused(),
        ImGui::GetItemID()};
  ImGui::EndDisabled();
  if (!available) {
    h.over = false;
    ImGui::PopClipRect();
  }
  semantics.push_back({role, label ? label : id, "", r, h.focus, disabled});
  if (h.focus && ImGui::GetIO().NavVisible)
    outline(r.inset(-3), theme.accent, 9, 2);
  return h;
}
float Context::animate(ImGuiID id, float target, float omega, float damping,
                       bool stopAtTarget) {
  auto [i, fresh] = motions.try_emplace(id, Motion{{target, 0}, generation});
  auto &m = i->second;
  bool stale = m.seen < generation - 1;
  m.seen = generation;
  const double before = m.spring.x;
  m.spring.advance(target, delta, omega, damping, theme.reduceMotion || stale);
  if (stopAtTarget && (before - target) * (m.spring.x - target) <= 0)
    m.spring = {target, 0};
  return m.spring.x;
}
void Context::fill(Rect r, Color c, float radius) {
  if (r.w > 0 && r.h > 0)
    draw->AddRectFilled(r.min(), r.max(), c, radius);
}
void Context::outline(Rect r, Color c, float radius, float weight) {
  draw->AddRect(r.min(), r.max(), c, radius, weight, 0);
}
void Context::text(Rect r, const std::string &s, float size, Color c, bool center,
                   float offset, [[maybe_unused]] bool systemKerning) {
  if (!c)
    c = theme.ink();

  auto font = ImGui::GetFont();
  float width = font->CalcTextSizeA(size, 1e6, 0, s.c_str()).x;
  baseline = std::round(r.y + r.h * .5f + size * .384615f + offset);
  const float x = r.x + (center ? (r.w - width) * .5f : 0);
  ImVec4 clip(r.x, r.y, r.x + r.w, r.y + r.h);
#ifdef MACUI_CORETEXT
  if (drawSystemText(*this, font, size, x, c, s.c_str(), clip, systemKerning, center))
    return;
#endif
  if (isEmbeddedFont(font)) {
    // A filtered atlas lookup between texels blurs an already antialiased
    // mask. Snap the mask, never the accumulating pen, in physical pixels.
    auto *baked = font->GetFontBaked(size);
    const float d = baked->RasterizerDensity, scale = size / baked->Size;
    const auto flags = draw->Flags;
    draw->Flags |= ImDrawListFlags_TextNoPixelSnap;
    float pen = x, line = baseline;
    const char *text = s.c_str();
    while (*text) {
      unsigned cp;
      text += ImTextCharFromUtf8(&cp, text, nullptr);
      if (cp == '\n') {
        line += size;
        pen = x;
      } else if (cp != '\r') {
        const float y = std::round(line * d) / d - baked->Ascent * scale;
        font->RenderChar(draw, size, {std::round(pen * d) / d, y}, c, cp, &clip);
        pen += baked->GetCharAdvance(cp) * scale;
      }
    }
    draw->Flags = flags;
    return;
  }
  draw->AddText(font, size, {std::round(x), baseline - font->GetFontBaked(size)->Ascent}, c,
                s.c_str(), nullptr, 0, &clip);
}
void Context::glass(Glass g) {
  glassBarrier(g, !glassCallback);
  if (!glassCallback) {
    const auto surface = rgb(theme.dark ? 0x252525 : 0xf7f7f7);
    fill({g.x, g.y, g.w, g.h}, surface, g.radius);
    if (g.w2 > 0 && g.h2 > 0)
      fill({g.x2, g.y2, g.w2, g.h2}, surface, g.radius2);
    return;
  }
  auto s = ImGui::GetIO().DisplayFramebufferScale;
  if (s.x != s.y)
    throw std::runtime_error("Nonuniform framebuffer scale");
  for (auto p : {&g.x, &g.y, &g.w, &g.h, &g.radius, &g.x2, &g.y2, &g.w2, &g.h2, &g.radius2,
                 &g.merge, &g.scale, &g.mirrorX, &g.trackCenter, &g.rail.start, &g.rail.end,
                 &g.rail.y, &g.rail.halfHeight, &g.arrow.base, &g.arrow.tip,
                 &g.arrow.halfWidth, &g.arrow.depth})
    *p *= s.x;
  g.dark = theme.dark;
  g.inactive |= !theme.active;
  g.opaque |= theme.opaque;
  auto a = draw->GetClipRectMin(), b = draw->GetClipRectMax();
  if (a.x >= b.x || a.y >= b.y)
    return;
  g.clip = {{int(a.x * s.x), int(a.y * s.x)},
            {uint32_t((b.x - a.x) * s.x), uint32_t((b.y - a.y) * s.x)}};
  draw->AddCallback(glassCallback, &g, sizeof(g));
  draw->AddCallback(ImGui::GetPlatformIO().DrawCallback_ResetRenderState);
}
void Context::checker(Rect r, float cell) {
  draw->PushClipRect(r.min(), r.max(), true);
  for (int j = 0; j * cell < r.h; j++)
    for (int i = 0; i * cell < r.w; i++)
      fill({r.x + i * cell, r.y + j * cell, cell, cell},
           rgb((i + j) % 2 ? 0x4488cc : 0xeeeeee));
  draw->PopClipRect();
}
} // namespace MacUI
