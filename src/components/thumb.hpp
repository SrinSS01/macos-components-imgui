#pragma once
#include <macui/ui.hpp>
#include <algorithm>

namespace MacUI::detail {
// Lift has its own ID. The switch can change direction while the lens stays up.
inline float lift(Context &ui, const char *id, Hit h, Thumb kind) {
  ImGui::PushID(id);
  auto key = ImGui::GetID("##thumb-lift");
  ImGui::PopID();
  const bool slider = kind == Thumb::Slider;
  // Dark 25F84 contour and transmission fits (tools/parameter-fitting/thumb.py).
  // Latency to first native presentation is not added to the input path.
  float a = ui.animate(key, !ui.disabled && h.down, slider ? 38.47662f : 12.61233f,
                       slider ? .999f : .44506f, true);
  return ui.disabled || a < 1.f / 255 ? 0.f : std::min(1.f, a);
}

inline Color mixColor(Color a, Color b, float t) {
  if (t <= 0)
    return a;
  if (t >= 1)
    return b;
  auto c = ImGui::ColorConvertU32ToFloat4(a), d = ImGui::ColorConvertU32ToFloat4(b);
  return ImGui::ColorConvertFloat4ToU32({std::lerp(c.x, d.x, t), std::lerp(c.y, d.y, t),
                                         std::lerp(c.z, d.z, t), std::lerp(c.w, d.w, t)});
}

// The visible fill and the thumb have different travel at the caps.
// The NSSlider endpoint sweep shows ~4 px of fill per normalized rail
// pixel until the boundary catches up to the inset thumb center.
inline float fillLength(float width, float center, float value) {
  if (value <= 0)
    return 0;
  if (value >= 1)
    return width;
  return std::clamp(center, std::max(0.f, width * (4 * value - 3)),
                    std::min(width, width * 4 * value));
}

inline float fillSlider(Context &ui, Rect track, float center, float value, Color color) {
  float length = fillLength(track.w, center - track.x, value);
  if (length > 0)
    ui.fill({track.x, track.y, length, track.h}, color, track.h * .5f);
  return length;
}

// Transmit the live track through the expanded capsule. The switch projection
// moves between the rail center and the thumb center as the thumb moves.
inline void drawThumb(Context &ui, Thumb kind, Rect r, Color rest, float a, float axis,
                      Rect track = {}, float fillWidth = 0, Color active = 0) {
  if (a && ui.glassCallback && !ui.theme.opaque) {
    Glass g{r.x, r.y, r.w, r.h, r.h / 2};
    g.thumb = kind;
    g.trackCenter = axis;
    if (track.h > 0) {
      const auto color = ImGui::ColorConvertU32ToFloat4(active);
      g.rail = {track.x, track.x + fillWidth, track.y + track.h / 2, track.h / 2,
                {color.x, color.y, color.z}};
    }
    g.press = a;
    g.blur = 0;
    g.shadow = a; // displaced halo outside the raised thumb
    // 7.351 pt at the 20 pt raised height (slider_lens.py).
    g.lens = kind == Thumb::Switch ? r.h / 3 : r.h * .367545f;
    auto c = ImGui::ColorConvertU32ToFloat4(rest);
    g.tint[0] = c.x;
    g.tint[1] = c.y;
    g.tint[2] = c.z;
    ui.glass(g);
    ui.onGlass(ImGui::GetItemID());
  } else {
    ui.fill(r, rest, r.h / 2);
  }
  if (ui.theme.contrast && (kind == Thumb::Slider || a))
    ui.outline(r, ui.theme.ink(), r.h / 2);
}
} // namespace MacUI::detail
