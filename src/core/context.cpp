#include <macui/ui.hpp>
#include <algorithm>
#include <stdexcept>
namespace MacUI {
#ifdef MACUI_CORETEXT
bool drawSystemText(const Context &, ImFont *, float, float, ImU32, const char *,
                    const ImVec4 &);
#endif
void Context::begin(double seconds, ImDrawCallback glass) {
  delta = generation ? std::max(0., seconds - time) : 0;
  time = seconds;
  ++generation;
  if (generation % 120 == 0)
    std::erase_if(motions, [&](auto &item) { return generation - item.second.seen > 120; });
  semantics.clear();
  glassCallback = glass;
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
  draw->PopClipRect();
  ImGui::End();
}
Hit Context::hit(const char *id, Rect r, const char *role, const char *label) {
  ImGui::SetCursorScreenPos(r.min());
  ImGui::BeginDisabled(disabled);
  bool c = ImGui::InvisibleButton(id, {r.w, r.h}, ImGuiButtonFlags_EnableNav);
  Hit h{c, ImGui::IsItemHovered(), ImGui::IsItemActive(), ImGui::IsItemFocused(),
        ImGui::GetItemID()};
  ImGui::EndDisabled();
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
                   float offset) {
  if (!c)
    c = theme.ink();

  auto font = ImGui::GetFont();
  float width = font->CalcTextSizeA(size, 1e6, 0, s.c_str()).x;
  baseline = std::round(r.y + r.h * .5f + size * .384615f + offset);
  const float x = r.x + (center ? (r.w - width) * .5f : 0);
  ImVec4 clip(r.x, r.y, r.x + r.w, r.y + r.h);
#ifdef MACUI_CORETEXT
  if (drawSystemText(*this, font, size, x, c, s.c_str(), clip))
    return;
#endif
  draw->AddText(font, size, {std::round(x), baseline - font->GetFontBaked(size)->Ascent}, c,
                s.c_str(), nullptr, 0, &clip);
}
void Context::glass(Glass g) {
  if (!glassCallback)
    throw std::logic_error("Provide a Vulkan glass draw callback");
  auto s = ImGui::GetIO().DisplayFramebufferScale;
  if (s.x != s.y)
    throw std::runtime_error("Nonuniform framebuffer scale");
  for (auto p : {&g.x, &g.y, &g.w, &g.h, &g.radius, &g.x2, &g.y2, &g.w2, &g.h2, &g.radius2,
                 &g.merge, &g.scale, &g.mirrorX, &g.trackCenter})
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
