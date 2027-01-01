#pragma once
#include <memory>
#include <cstdint>
#ifndef __EMSCRIPTEN__
#include <vulkan/vulkan.h>
#endif

namespace MacUI {

enum class Thumb { None, Slider, Switch };

// Coordinates, radii and merge distances are physical pixels. Optical lengths
// are in points multiplied by scale. tint is straight sRGB + strength.
struct Glass {
  float x{}, y{}, w{}, h{}, radius{};
  float scale{1}, blur{4}, lens{43.96f}, rim{1}, shadow{.114f}, saturation{1.94f}, press{};
  bool dark{}, opaque{}, inactive{};
  float tint[4]{};
  int debug{}; // 0 composite, 1 source, 2 coverage, 3 refraction, 4 scatter, 5
               // rim
  float x2{}, y2{}, w2{}, h2{}, radius2{}, merge{};
  // Positive x mirrors content to its right into a leading glass surface.
  // In physical pixels for raw Vulkan, points when submitted via Context.
  float mirrorX{};
  bool sidebar{};  // 25F84 sidebar corner and neutral transfer fit
  // Empty = whole target. Web builds do not require any Vulkan headers.
#ifdef __EMSCRIPTEN__
  struct {
    struct { int32_t x, y; } offset;
    struct { uint32_t width, height; } extent;
  } clip{};
#else
  VkRect2D clip{};
#endif
  // Single-capsule tracking material. press is the lift fraction, tint.rgb
  // is the opaque resting color, trackCenter is the switch rail midpoint.
  Thumb thumb{};
  float trackCenter{};
  bool capsule{}; // circular end caps for navigation controls
  bool media{}; // Video overlay. tint[3] carries visibility.
  // Painted slider segment or full switch rail, in the same coordinate space as the thumb.
  // The accent remains available for ambient reflections even at zero fill.
  struct {
    float start{}, end{}, y{}, halfHeight{};
    float rgb[3]{}; // straight sRGB accent, including when the switch is off
  } rail;
  // Optional popover arrow. Positive depth points up, negative down.
  // Uses the second shape slot and cannot be combined with a merge.
  struct {
    float base{}, tip{}, halfWidth{}, depth{};
  } arrow;
  enum class MediaTone { Inline, Panel, Transport, Menu };
  MediaTone mediaTone = MediaTone::Inline;
  bool scrollEdge{}; // toolbar plus 28 pt soft transition
  bool bottomEdge{}; // mirror the scroll edge for a pinned footer
  bool dialog{}; // 25F84 alert material, sampled after host dimming
  // Second draw only, following the identical dialog pass and its foreground
  // mesh. Blend its saved backdrop back over the group without a second copy.
  float dialogFade{};
  // A flush trailing sidebar samples nearby light on its left.
  bool trailingSidebar{};
};

#ifndef __EMSCRIPTEN__
// Single-queue recorder. Destroy after pending submissions have completed.
// LOAD render pass, opaque sRGB bytes on UNORM attachment, TRANSFER_SRC usage.
// Call outside a render pass with target in COLOR_ATTACHMENT_OPTIMAL.
// Frame indices [0,8) identify fence-protected resources. Multiple ordered
// draws in one frame can share a single snapshot through explicit barriers.
class GlassRenderer {
public:
  GlassRenderer(VkPhysicalDevice, VkDevice, VkRenderPass, VkFormat);
  ~GlassRenderer();
  GlassRenderer(const GlassRenderer &) = delete;
  GlassRenderer &operator=(const GlassRenderer &) = delete;
  void draw(VkCommandBuffer, VkImage target, VkExtent2D, const Glass &, uint32_t frameIndex,
            uint32_t passIndex, VkFramebuffer);

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
#endif
} // namespace MacUI
