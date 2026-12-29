#pragma once
#include <algorithm>
#include <cmath>
#include <string_view>

namespace WindowCorners {
// Client-side decoration defaults for Breeze and Adwaita. SDL exposes no
// cross-desktop theme radius. XDG_CURRENT_DESKTOP can contain several names.
inline int linuxRadius(std::string_view desktop) {
  while (!desktop.empty()) {
    auto end = desktop.find(':');
    if (desktop.substr(0, end) == "KDE")
      return 5;
    if (end == desktop.npos)
      break;
    desktop.remove_prefix(end + 1);
  }
  return 12;
}

// Emit nonoverlapping, y-sorted bands at pixel centers for both X Shape
// and the Wayland input region. A resize costs O(radius), not O(area).
template <typename Add> void bands(int width, int height, int radius, Add add) {
  if (width <= 0 || height <= 0)
    return;
  radius = std::clamp(radius, 0, std::min(width, height) / 2);
  auto row = [&](int y, int depth) {
    const double dy = radius - depth - .5;
    int inset = int(std::round(radius - std::sqrt(double(radius) * radius - dy * dy)));
    add(inset, y, width - 2 * inset, 1);
  };
  for (int i = 0; i < radius; ++i)
    row(i, i);
  if (height > radius * 2)
    add(0, radius, width, height - 2 * radius);
  for (int i = radius - 1; i >= 0; --i)
    row(height - 1 - i, i);
}
} // namespace WindowCorners
