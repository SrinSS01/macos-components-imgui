#pragma once
#include "ui.hpp"
#include <algorithm>
namespace MacUI {
inline void superellipse(ImDrawList *draw, Rect r, Color c, float radius, double exponent) {
  radius = std::min({r.w * .5f, r.h * .5f, radius});
  for (int k = 0; k < 4; k++) {
    float cx = r.x + ((k == 0 || k == 3) ? r.w - radius : radius);
    float cy = r.y + (k < 2 ? r.h - radius : radius);
    for (int j = 0; j <= 10; j++) {
      double t = (k + j * .1) * 1.5707963267948966;
      auto coord = [&](double a) {
        return float(radius * std::copysign(std::pow(std::abs(a), 2 / exponent), a));
      };
      draw->PathLineTo({cx + coord(std::cos(t)), cy + coord(std::sin(t))});
    }
  }
  draw->PathFillConvex(c);
}
// Regular 25F84 button and NSPopUpButton.
inline void bezel(ImDrawList *draw, Rect r, Color c) {
  superellipse(draw, r, c, 8.892f * r.h / 24, 3.22774);
}
} // namespace MacUI
