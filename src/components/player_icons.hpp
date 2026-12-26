#pragma once
#include <macui/ui.hpp>

// Player glyphs in logical points, centered in the corresponding hit target.
// Use paths for the open contours so intersections don't double the opacity.
namespace MacUI::detail::player {
inline void pictureInPicture(ImDrawList *d, float x, float y, Color c) {
  d->PathLineTo({x - 2, y + 3.5f});
  d->PathArcTo({x - 6, y + 2}, 1.5f, 1.5708f, 3.1416f, 5);
  d->PathArcTo({x - 6, y - 4.25f}, 1.5f, 3.1416f, 4.7124f, 5);
  d->PathArcTo({x + 3, y - 4.25f}, 1.5f, -1.5708f, 0, 5);
  d->PathLineTo({x + 4.5f, y - 2});
  d->PathStroke(c, 1);
  d->AddRectFilled({x - 1.7f, y - 1}, {x + 8.5f, y + 7}, c, 1.8f);
  d->AddLine({x - 5, y - 4}, {x - 3, y - 2}, c, 1);
  d->PathLineTo({x - 4.5f, y - 1.5f});
  d->PathLineTo({x - 2.5f, y - 1.5f});
  d->PathLineTo({x - 2.5f, y - 3.5f});
  d->PathStroke(c, 1);
}
inline void share(ImDrawList *d, float x, float y, Color c) {
  d->PathLineTo({x - 2, y - 2.5f});
  d->PathArcTo({x - 3.5f, y - .5f}, 2, -1.5708f, -3.14159f, 6);
  d->PathArcTo({x - 3.5f, y + 4.5f}, 2, 3.14159f, 1.5708f, 6);
  d->PathArcTo({x + 3.25f, y + 4.5f}, 2, 1.5708f, 0, 6);
  d->PathArcTo({x + 3.25f, y - .5f}, 2, 0, -1.5708f, 6);
  d->PathLineTo({x + 2, y - 2.5f});
  d->PathStroke(c, 1.05f);
  d->AddLine({x - 1, y + 1}, {x - 1, y - 7}, c, 1.1f);
  d->PathLineTo({x - 3, y - 4.5f});
  d->PathLineTo({x - .5f, y - 7});
  d->PathLineTo({x + 2, y - 4.5f});
  d->PathStroke(c, 1.1f);
}
inline void speaker(ImDrawList *d, float x, float y, float gain, Color c) {
  d->AddRectFilled({x - 9, y - 2.5f}, {x - 5, y + 3}, c, 1);
  d->PathLineTo({x - 5, y - 2.5f});
  d->PathArcTo({x - 2, y - 4.5f}, .8f, -2.35f, 0, 6);
  d->PathArcTo({x - 2, y + 5}, .8f, 0, 2.35f, 6);
  d->PathLineTo({x - 5, y + 3});
  d->PathFillConvex(c);
  if (gain <= 0)
    d->AddLine({x - 8, y - 7}, {x + 6, y + 7}, c, 1.6f);
  else
    for (int i = 0; i < 3 && gain > i / 3.f; ++i) {
      d->PathArcTo({x - 1.7f, y + .25f}, 3.1f + 2.9f * i, -.68f, .68f, 12);
      d->PathStroke(c, 1.05f);
    }
}
inline void subtitles(ImDrawList *d, float x, float y, Color c) {
  d->PathLineTo({x - 3.5f, y + 5.8f});
  d->PathLineTo({x - 3.5f, y + 3.75f});
  d->PathArcTo({x - 4.5f, y + 1.75f}, 2, 1.5708f, 3.1416f, 6);
  d->PathArcTo({x - 4.5f, y - 3.5f}, 2, 3.1416f, 4.7124f, 6);
  d->PathArcTo({x + 4.5f, y - 3.5f}, 2, -1.5708f, 0, 6);
  d->PathArcTo({x + 4.5f, y + 1.75f}, 2, 0, 1.5708f, 6);
  d->PathLineTo({x - .5f, y + 3.75f});
  d->PathStroke(c, 1.f, ImDrawFlags_Closed);
  auto dash = [&](float start, float end, float dy) {
    d->AddRectFilled({x + start, y + dy}, {x + end, y + dy + 1}, c);
  };
  dash(-4, -1, -1);
  dash(0, 4, -1);
  dash(-4, -3, 1);
  dash(-2, 1, 1);
  dash(2, 4, 1);
}
inline void audio(ImDrawList *d, float x, float y, Color c) {
  // The 13 px waveform ring is centered on a pixel in the resting capture.
  x += .5f;
  y += .5f;
  d->PathArcTo({x, y}, 6, 0, 6.283185f * 39 / 40, 39);
  d->PathStroke(c, 1.1f, ImDrawFlags_Closed);
  constexpr float heights[] = {1, 3.5f, 1.8f, 2.7f, 1};
  for (int i = 0; i < 5; ++i) {
    float dx = x + (i - 2) * 1.75f;
    d->PathLineTo({dx, y - heights[i]});
    d->PathLineTo({dx, y + heights[i]});
    d->PathStroke(c, 1.f);
  }
}
inline void fullscreen(ImDrawList *d, float x, float y, bool expanded, Color c) {
  for (float sign : {-1.f, 1.f}) {
    float tip = expanded ? 1.3f : 6.5f;
    float tail = expanded ? 6.5f : 1.3f;
    auto pt = [&](float a, float b) { return ImVec2{x + a * sign, y + b * sign}; };
    d->PathLineTo(pt(tail, tip));
    d->PathLineTo(pt(tip, tip));
    d->PathLineTo(pt(tip, tail));
    d->PathStroke(c, 1.5f);
    d->PathLineTo(pt(tail, tail));
    d->PathLineTo(pt(tip, tip));
    d->PathStroke(c, 1.5f);
  }
}
} // namespace MacUI::detail::player
