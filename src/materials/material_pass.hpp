#pragma once
#include <macui/glass.hpp>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace MacUI::detail {
// Backend-independent physical scissor and shader packet. Both renderers
// copy the same aligned source region and build the same number of mips.
struct MaterialPass {
  int x, y, width, height;
  float uniform[8][4];
};
static_assert(sizeof(MaterialPass::uniform) == 128);

inline MaterialPass prepareMaterial(const Glass &g, int width, int height, uint32_t count) {
  if (!width || !height || g.w <= 0 || g.h <= 0 || g.scale <= 0)
    return {};
  const bool pair = g.w2 > 0 && g.h2 > 0;
  const bool arrow = g.arrow.depth != 0 && g.arrow.halfWidth > 0;
  if (arrow && (pair || g.thumb != Thumb::None))
    throw std::invalid_argument("The popover arrow needs its own secondary shape slot");
  const float press = std::clamp(g.press, 0.f, 1.f);
  const float spread =
      g.scale * (g.shadow > 0 ? 48.f : 2.f) + (pair ? std::max(0.f, g.merge) * .25f : 0.f);
  int x0 = int(std::floor((pair ? std::min(g.x, g.x2) : g.x) - spread));
  int y0 = int(std::floor((pair ? std::min(g.y, g.y2) : g.y) - spread));
  int x1 = int(std::ceil((pair ? std::max(g.x + g.w, g.x2 + g.w2) : g.x + g.w) + spread));
  int y1 = int(std::ceil((pair ? std::max(g.y + g.h, g.y2 + g.h2) : g.y + g.h) + spread));
  if (arrow) {
    const float tipY = (g.arrow.depth > 0 ? g.y : g.y + g.h) - g.arrow.depth;
    x0 = std::min(x0, int(std::floor(g.arrow.tip - spread)));
    x1 = std::max(x1, int(std::ceil(g.arrow.tip + spread)));
    y0 = std::min(y0, int(std::floor(tipY - spread)));
    y1 = std::max(y1, int(std::ceil(tipY + spread)));
  }
  if (g.clip.extent.width && g.clip.extent.height) {
    x0 = std::max(x0, g.clip.offset.x);
    y0 = std::max(y0, g.clip.offset.y);
    x1 = std::min(x1, g.clip.offset.x + int(g.clip.extent.width));
    y1 = std::min(y1, g.clip.offset.y + int(g.clip.extent.height));
  }
  x0 = std::max(x0, 0);
  y0 = std::max(y0, 0);
  x1 = std::min(x1, width);
  y1 = std::min(y1, height);
  if (x0 >= x1 || y0 >= y1)
    return {};

  const float radius = std::max(1.f, g.blur * g.scale * (1.f + .25f * press));
  const uint32_t top = std::min(count - 1, uint32_t(std::ceil(std::log2(radius))));
  const int align = 1 << top;
  const int margin = int(std::ceil(std::abs(g.lens) * g.scale * 1.25f + 2 * radius)) + align;
  // Align the sampling lattice to screen coordinates, not the moving shape.
  int left = std::max(0, x0 - margin) / align * align;
  int upper = std::max(0, y0 - margin) / align * align;
  // The original scene is still required for the shadow and AA fringe.
  // Include the reflected footprint in the same fence-protected snapshot.
  const float mirror = std::clamp(g.mirrorX, 0.f, float(width));
  // Sidebar light samples a fixed strip next to the pane. It never needs
  // the whole mirrored detail region. The blur margin covers the strip.
  const int right = g.sidebar ? x1 : std::max(x1, int(std::ceil(2 * mirror - x0)));
  int w = std::min(width, ((right + margin + align - 1) / align) * align) - left;
  int h = std::min(height, ((y1 + margin + align - 1) / align) * align) - upper;

  MaterialPass pass{x0, y0, x1 - x0, y1 - y0, {
      {g.x, g.y, g.w, g.h},
      {g.thumb == Thumb::None ? g.x2 : g.trackCenter, g.y2, pair ? g.w2 : 0.f, g.h2},
      {g.tint[0], g.tint[1], g.tint[2], std::clamp(g.tint[3], 0.f, 1.f)},
      {g.radius, g.radius2, g.merge, g.scale},
      {g.blur, g.lens, g.rim, g.shadow},
      {g.saturation, press, float(g.dark), float(g.opaque)},
      {float(left), float(upper), float(w), float(h)},
      {float(g.debug), float(top), mirror,
       float(g.inactive) + 2.f * float(g.sidebar) + 4.f * float(g.thumb) +
           16.f * float(g.capsule) + 32.f * float(g.media) +
           128.f * float(g.mediaTone) + 512.f * float(g.scrollEdge) +
           1024.f * float(g.bottomEdge) + 2048.f * float(g.dialog)}}};
  auto &push = pass.uniform;
  if (g.sidebar && g.trailingSidebar)
    push[7][3] += 8192;
  if (g.dialog && g.dialogFade > 0) {
    push[7][3] += 4096;
    push[2][3] = std::min(g.dialogFade, 1.f);
  }
  // Tracking thumbs are single capsules. Reuse the unused second shape, merge
  // parameters and tint strength to stay within Vulkan's 128 byte minimum.
  if (arrow) {
    push[7][3] += 64;
    push[1][0] = g.arrow.base;
    push[1][1] = g.arrow.tip;
    push[1][2] = g.arrow.halfWidth;
    push[1][3] = g.arrow.depth;
  } else if (g.thumb == Thumb::Slider || (g.thumb == Thumb::Switch && g.rail.halfHeight > 0)) {
    push[1][0] = g.rail.start;
    push[1][1] = g.rail.end;
    push[1][2] = g.rail.y;
    push[1][3] = g.rail.halfHeight;
    push[3][1] = g.rail.rgb[0];
    push[3][2] = g.rail.rgb[1];
    push[2][3] = g.rail.rgb[2];
  }
  return pass;
}
} // namespace MacUI::detail
