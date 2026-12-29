#pragma once
#include <algorithm>
#include <iterator>

namespace MacUI::detail {
struct DialogPose {
  float scale = .9f, opacity = 0, veil = 0;
  static constexpr DialogPose shown() { return {1, 1, 1}; }
};

// Reduced keyframes from reference/measurements/dialog/motion.json (25F84).
// The first visible frame is already moving. Use the preceding clear frame
// as the opening origin, excluding variable process / sheet creation latency.
inline DialogPose dialogPose(bool opening, double seconds, DialogPose origin) {
  struct Sample {
    float ms, width, opacity, veil;
  };
  static constexpr Sample enter[] = {
      {0, 234, 0, 0},          {17, 235, .205f, .140f}, {46, 237, .407f, .226f},
      {75, 242, .694f, .366f}, {92, 246, .81f, .441f},  {121, 252, .953f, .548f},
      {133, 257, .991f, .559f}, {150, 264, 1, .656f},    {179, 262, 1, .763f},
      {221, 261, 1, .871f},    {233, 260, 1, .936f},    {246, 260, 1, .979f},
      {275, 260, 1, 1}};
  static constexpr Sample leave[] = {
      {0, 260, 1, 1},           {23, 259, .891f, .978f}, {52, 257, .831f, .914f},
      {98, 253, .698f, .763f},  {139, 248, .53f, .581f}, {152, 247, .489f, .548f},
      {181, 244, .397f, .419f},
      {218, 240, .255f, .29f},  {248, 237, .148f, .151f},
      {277, 235, .055f, .043f}, {295, 234, 0, 0}};
  const float ms = float(seconds * 1000);
  const auto *a = opening ? enter : leave;
  const auto *end = opening ? enter + std::size(enter) : leave + std::size(leave);
  while (a + 1 < end && ms >= a[1].ms)
    ++a;
  if (a + 1 == end)
    return opening ? DialogPose::shown() : DialogPose{};
  const auto &b = a[1];
  const float t = std::max(0.f, (ms - a->ms) / (b.ms - a->ms));
  auto sample = [t](float x, float y) { return x + (y - x) * t; };
  const float width = sample(a->width, b.width);
  const float alpha = sample(a->opacity, b.opacity);
  const float veil = sample(a->veil, b.veil);
  // Reversing a partially completed transition starts from its current pose.
  if (opening)
    return {origin.scale + (1 - origin.scale) * ((width - 234) / 26),
            origin.opacity + (1 - origin.opacity) * alpha, origin.veil + (1 - origin.veil) * veil};
  return {.9f + (origin.scale - .9f) * ((width - 234) / 26),
          origin.opacity * alpha, origin.veil * veil};
}
} // namespace MacUI::detail
