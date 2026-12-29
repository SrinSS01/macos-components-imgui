#pragma once
#include "app.hpp"
#include <macui/field.hpp>
#include <macui/pickers.hpp>
#include <macui/selection.hpp>
#include <macui/tokens.hpp>
#include <macui/views.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <array>
using namespace MacUI;
inline void strong(Context &u, Rect r, const std::string &s, float size = 14, Color c = 0,
                   bool center = false) {
  auto &fonts = ImGui::GetIO().Fonts->Fonts;
  ImGui::PushFont(fonts[1], size);
  u.text(r, s, size, c, center);
  ImGui::PopFont();
}
inline std::string number(double n, int digits = 2) {
  char s[40];
  std::snprintf(s, sizeof s, "%.*f", digits, n);
  return s;
}
inline Color secondary(Context &u) { return rgb(u.theme.dark ? 0x333337 : 0xf4f4f7); }
inline void setting(Context &u, Rect r, const std::string &title, bool last = false) {
  u.text({r.x + 16, r.y, r.w - 30, r.h}, title);
  if (!last)
    separator(u, {r.x + 16, r.y + r.h - 1, r.w - 32, 1});
}
void componentPage(Context &, Rect, int, int, float, int &);
void accentPicker(Context &, Rect, int &);
void landscape(Context &, Rect, double);
void opticsLab(Context &, Rect);
void comparison(Context &, Rect, bool);
void fixture(Context &, App &);
