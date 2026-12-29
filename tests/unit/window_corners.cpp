#include "../../apps/showcase/window_corners.hpp"
#include <vector>

int main() {
  using namespace WindowCorners;
  if (linuxRadius("KDE") != 5 || linuxRadius("other:KDE") != 5 ||
      linuxRadius("ubuntu:GNOME") != 12 || linuxRadius("") != 12)
    return 1;
  // Compare every pixel of the native input bands with the circular mask,
  // including odd sizes, scale changes, and the maximized/fullscreen reset.
  for (int radius : {0, 5, 12, 15, 24}) {
    constexpr int width = 103, height = 79;
    std::vector<int> pixels(width * height);
    int next = 0;
    bool valid = true;
    bands(width, height, radius, [&](int x, int y, int w, int h) {
      if (y != next || x < 0 || w <= 0 || h <= 0 || x + w > width || y + h > height) {
        valid = false;
        return;
      }
      next += h;
      for (int j = y; j < y + h; ++j)
        for (int i = x; i < x + w; ++i)
          ++pixels[j * width + i];
    });
    if (!valid || next != height)
      return 2;
    for (int y = 0; y < height; ++y)
      for (int x = 0; x < width; ++x) {
        double dx = std::max(0., radius - std::min(x, width - 1 - x) - .5);
        double dy = std::max(0., radius - std::min(y, height - 1 - y) - .5);
        if (pixels[y * width + x] != (std::hypot(dx, dy) <= radius))
          return 3;
      }
  }
}
