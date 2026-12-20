#include <macui/geometry.hpp>
#include <macui/ui.hpp>
#include <algorithm>
namespace MacUI {
bool Context::button(const char *id, Rect r, const std::string &title, Style style) {
  auto h = hit(id, r, "button", title.c_str());
  bool primary = style == Style::Prominent;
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
       : primary                    ? rgb(0xffffff)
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
  if (h.clicked)
    on = !on;
  semantics.back().value = on ? "on" : "off";
  auto t = animate(h.id, on, 13.578925f, .724469f);
  float width = r.w + (m.width - 54) * scale, height = m.height * scale;
  r = {r.x + (r.w - width) / 2, r.y + (r.h - height) / 2, width, height};
  float inset = m.inset * scale, thumb = m.thumb * scale;
  float u = r.h / 24;
  Rect knob{r.x + inset + (r.w - thumb - inset * 2) * t, r.y + inset, thumb, r.h - inset * 2};
  // Integrate unit-alpha elliptical contours of the measured shadow.
  for (int j = 0; j < 15; ++j) {
    float level = std::sqrt(-2 * std::log((j + .5f) / 15)) * u;
    draw->AddEllipseFilled({knob.x + knob.w / 2 - .056f * u, knob.y + knob.h / 2 + 2.854f * u},
                           {13.785f * level, 11.977f * level}, rgb(0, 1));
  }
  Color track =
      theme.accent == rgb(0xf74f9e) ? rgb(theme.dark ? 0xf7549f : 0xf04d99) : theme.accent;
  fill(r,
       disabled ? rgb(0xeba6c7)
       : on     ? track
                : rgb(theme.dark ? 0x666668 : 0xd6d6d6),
       r.h / 2);
  fill(knob, theme.dark && on ? rgb(0xfee5f1) : rgb(0xffffff), knob.h / 2);
  if (h.down)
    fill(r, rgb(0, 22), r.h / 2);
  if (theme.contrast)
    outline(r, theme.ink(), r.h / 2);
  return h.clicked;
}
bool Context::menu(const char *id, Rect r, const std::vector<std::string> &choices,
                   int &index) {
  if (choices.empty())
    return false;
  index = std::clamp(index, 0, int(choices.size() - 1));
  auto h = hit(id, r, "popup", choices[index].c_str());
  bezel(draw, r, theme.face());
  if (h.down)
    fill(r, rgb(0, 26), 6);
  text({r.x + 12, r.y, r.w - 34, r.h}, choices[index], 13 * theme.size);
  for (int d : {-1, 1}) {
    float x = r.x + r.w - 13.5f, y = r.y + r.h / 2 + d * 2;
    draw->AddLine({x - 3, y}, {x, y + d * 2.5f}, theme.ink(), 1.4f);
    draw->AddLine({x, y + d * 2.5f}, {x + 3, y}, theme.ink(), 1.4f);
  }
  ImGui::PushID(id);
  if (h.clicked)
    ImGui::OpenPopup("options");
  float w = std::max(r.w, 165.f), height = choices.size() * 26 + 12;
  ImGui::SetNextWindowPos({r.x, r.y - index * 26 - 6});
  ImGui::SetNextWindowSize({w, height});
  bool changed = false;
  if (ImGui::BeginPopup("options", ImGuiWindowFlags_NoBackground |
                                       ImGuiWindowFlags_NoDecoration |
                                       ImGuiWindowFlags_NoMove)) {
    auto old = draw;
    draw = ImGui::GetWindowDrawList();
    auto p = ImGui::GetWindowPos();
    draw->PushClipRectFullScreen();
    Rect panel{p.x, p.y, w, height};
    for (int i = 12; i > 0; i--)
      fill(panel.inset(-i), rgb(0, 3), 13 + i);
    fill(panel, rgb(theme.dark ? 0x333335 : 0xf7f7f7), 13);
    for (int i = 0; i < choices.size(); ++i) {
      ImGui::PushID(i);
      Rect row{p.x + 5, p.y + 6 + i * 26, w - 10, 26};
      auto item = hit("item", row, "menuitem", choices[i].c_str());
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
    draw->PopClipRect();
    draw = old;
    ImGui::EndPopup();
  }
  ImGui::PopID();
  return changed;
}
void Context::popover(Rect r, const std::string &title) {
  auto x = r.x + r.w / 2;
  for (int i = 0; i < 2; i++) {
    auto c = i ? rgb(theme.dark ? 0x252525 : 0xf7f7f7) : rgb(theme.dark ? 0x3d3d3d : 0xffffff);
    fill(r.inset(i), c, 20 - i);
    draw->AddTriangleFilled({x - 13, r.y + 2.f + i}, {x, r.y - 12.f + i},
                            {x + 13, r.y + 2.f + i}, c);
  }
  text(r, title, 13, rgb(theme.dark ? 0xe9e9e9 : 0x454545), true);
}
} // namespace MacUI
