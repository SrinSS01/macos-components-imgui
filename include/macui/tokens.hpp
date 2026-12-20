#pragma once
#include "ui.hpp"
#include <array>
#include <string_view>
namespace MacUI {
struct Accent {
  std::string_view name;
  unsigned srgb;
};
inline constexpr std::array<Accent, 8> accents{{{"blue", 0x007aff},
                                                {"purple", 0x953d96},
                                                {"pink", 0xf74f9e},
                                                {"red", 0xe0383e},
                                                {"orange", 0xf7821b},
                                                {"yellow", 0xffc726},
                                                {"green", 0x62ba46},
                                                {"graphite", 0x989898}}};
struct Size {
  const char *name;
  float width, height, font;
};
inline constexpr Size sizes[] = {{"mini", 56, 16, 9},
                                 {"small", 68, 20, 11},
                                 {"regular", 79, 24, 13},
                                 {"large", 83, 28, 13},
                                 {"extraLarge", 91, 36, 13}};
} // namespace MacUI
