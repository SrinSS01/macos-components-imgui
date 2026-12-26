#include "studio.hpp"
#include <macui/sidebar.hpp>

namespace {
struct Print {
  const char *name;
  unsigned sky, horizon, sun, hills, foreground;
};
constexpr Print series[] = {
    {"Ember", 0xea334e, 0xffc67d, 0xffedb5, 0xf45b37, 0x4a1231},
    {"Lagoon", 0x046b7f, 0x9ceacb, 0xf9ffda, 0x32beac, 0x033869},
    {"Violet hour", 0x4224bc, 0xf7abda, 0xfff1fa, 0x925be2, 0x151568},
    {"Dunes", 0xed8243, 0xffe4a2, 0xfffbd2, 0xf4ad41, 0x83334e},
    {"Glacier", 0x1654c5, 0x9ae4ff, 0xccffff, 0x429cef, 0x0d265e},
    {"Orchard", 0x308953, 0xe0f38a, 0xffffd0, 0x97c548, 0x024948},
};

// Original vector prints. Draw the same geometry across the divider so
// transmission always has real pixels behind the sidebar.
void print(Context &u, Rect r, int index, Color background) {
  auto &art = series[index];
  auto d = u.draw;
  d->AddRectFilledMultiColor(r.min(), r.max(), rgb(art.sky), rgb(art.sky), rgb(art.horizon),
                             rgb(art.horizon));
  d->AddCircleFilled({r.x + r.w * (.33f + .30f * (index % 2)), r.y + .33f * r.h},
                     .18f * r.w, rgb(art.sun), 64);
  for (int layer = 0; layer < 6; ++layer) {
    float t = layer / 5.f;
    auto a = ImGui::ColorConvertU32ToFloat4(rgb(art.hills));
    auto b = ImGui::ColorConvertU32ToFloat4(rgb(art.foreground));
    Color ink = ImGui::ColorConvertFloat4ToU32({a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t,
                                                a.z + (b.z - a.z) * t, 1});
    auto ridge = [&](float x) {
      float phase = 1.8f * layer + 2.2f * index;
      float y = .48f + .39f * t + .074f * std::sin(x * 4.9f + phase) +
                .037f * std::cos(x * (9.f + index) + phase * 2);
      return ImVec2{r.x + x * r.w, r.y + y * r.h};
    };
    auto flags = d->Flags;
    d->Flags &= ~ImDrawListFlags_AntiAliasedFill;
    for (int i = 0; i < 64; ++i) {
      auto left = ridge(i / 64.f), right = ridge((i + 1) / 64.f);
      d->AddQuadFilled(left, right, {right.x, r.max().y}, {left.x, r.max().y}, ink);
    }
    d->Flags = flags;
    for (int i = 0; i <= 64; ++i)
      d->PathLineTo(ridge(i / 64.f));
    d->PathStroke(ink, 1.25f);
  }
  u.outline(r.inset(-5), background, 18, 11);
  u.outline(r, rgb(0, 20), 13);
  strong(u, {r.x, r.max().y + 9, r.w, 22}, art.name, 14);
}

struct Lab {
  int source = 0;
  float gap = 28, direction = -1;
  bool playing = false;
  void position(float x) {
    gap = x;
    playing = false;
  }
};
} // namespace

void sidebarLab(Context &u, Rect r, const SidebarLayout &layout) {
  static Lab demo;
  const float edge = layout.detail.x;
  const float right = r.max().x;
  const float start = -std::max(0.f, layout.pane.w - 10), end = 240;
  const float width = demo.source == 0 ? 172 : 144;
  const float bottom = r.max().y;
  const float controls = bottom - 144;
  Rect stage{edge + 3, r.y + 46, right - edge - 3, controls - r.y - 68};
  segments(u, "artwork", {r.x, r.y, 365, 28}, {"Gallery", "Red", "Green", "Blue", "Photo"},
           demo.source);
  if (u.button("play", {right - 173, r.y, 90, 28}, demo.playing ? "Pause" : "Play",
               Style::Prominent))
    demo.playing = !demo.playing;
  if (u.button("reset", {right - 72, r.y, 72, 28}, "Reset"))
    demo = {};
  auto hit = u.hit("artwork-strip", stage, "group", "Scroll artwork");
  auto &io = ImGui::GetIO();
  if (hit.over || hit.down)
    ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
  if (hit.down && !ImGui::IsItemActivated())
    demo.position(demo.gap + io.MouseDelta.x);
  if (hit.over && (io.MouseWheelH || io.MouseWheel))
    demo.position(demo.gap + 26 * (io.MouseWheelH ? -io.MouseWheelH : io.MouseWheel));
  if (demo.playing) {
    demo.gap += demo.direction * 84 * u.delta;
    if (demo.gap < start || demo.gap > end) {
      demo.direction *= -1;
      demo.gap = 2 * std::clamp(demo.gap, start, end) - demo.gap;
    }
  }
  demo.gap = std::clamp(demo.gap, start, end);

  strong(u, {r.x, controls, r.w, 22}, "Position");
  group(u, {r.x, controls + 28, r.w, 106});
  float v = (demo.gap - start) / (end - start);
  if (slider(u, "Distance from sidebar", {r.x + 18, controls + 46, r.w - 202, 16}, v))
    demo.position(start + v * (end - start));
  separator(u, {r.x + 16, controls + 80, r.w - 32, 1});
  constexpr const char *names[] = {"Far", "Near", "Touching", "Halfway", "Underneath"};
  const float gaps[] = {96, 28, 0, -width / 2, std::max(start, -176.f)};
  float step = (r.w - 26) / 5;
  for (int i = 0; i < 5; ++i) {
    Rect box{r.x + 18 + step * i, controls + 94, step - 10, 26};
    if (u.button(names[i], box, names[i]))
      demo.position(gaps[i]);
  }
  float gap = std::round(demo.gap);
  std::string status = gap == 0 ? "Touching" : number(std::abs(gap), 0) +
                                              (gap < 0 ? " pt under" : " pt away");
  strong(u, {right - 162, controls + 39, 144, 29}, layout.fraction ? status : "Sidebar hidden",
         14, 0, true);
  u.text({r.x, controls - 34, r.w, 24},
         layout.fraction ? "Drag or scroll the artwork to move it beneath the sidebar."
                         : "Show the sidebar to see how the glass responds.",
         13, u.theme.muted());

  float x = edge + gap;
  auto d = u.draw;
  d->PushClipRect({0, stage.y}, stage.max(), true);
  float mid = stage.y + (stage.h - 20) * .5f;
  if (!demo.source) {
    float height = std::min(244.f, stage.h - 60);
    for (int i = 0; i < int(std::size(series)); ++i)
      print(u, {x + i * 197, mid - height * .5f - 14, 172, height}, i,
            rgb(u.theme.dark ? 0x1c1c1e : 0xf6f6f8));
  } else {
    Rect swatch{x, mid - 56, 144, 112};
    if (demo.source == 4)
      photograph(d, swatch.min(), swatch.max(), false);
    else
      u.fill(swatch, rgb(0xff0000 >> (8 * (demo.source - 1))));
  }
  d->PopClipRect();
}
