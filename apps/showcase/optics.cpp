#include "studio.hpp"
#include <macui/icons.hpp>
// Procedural moving test scene. Each band is tessellated between two
// independently moving contours. The bands are content behind the glass.
void landscape(Context &u, Rect r, double t) {
  auto d = u.draw;
  Color sky = rgb(0x543ae5), mid = rgb(0xf194df), warm = rgb(0xffad72);
  d->AddRectFilledMultiColor(r.min(), r.max(), sky, mid, warm, rgb(0x95caff));
  const std::array<std::array<unsigned, 4>, 5> palette{
      {{0x9c74fd, 0xffebc2, 0xff7b98, 0xff8c45},
       {0xffeaf0, 0xff525e, 0x9935de, 0x542ddd},
       {0xf066ad, 0x782bdc, 0x1b2b9d, 0x7788ea},
       {0x8b62ff, 0x4ab8ff, 0x0047ce, 0x0bc8f4},
       {0x1b44ee, 0x83f0ff, 0x062581, 0x1024bb}}};
  for (int j = 0; j < 5; j++) {
    auto edge = [=](float x) {
      return float(r.y + r.h * (.16 + j * .145 + .14 * std::sin(4.8 * x + 1.2 * j + .42 * t) +
                                .09 * std::sin(7.6 * x - 1.35 * j - .36 * t) + .19 * (.5 - x)));
    };
    auto c = palette[j];
    auto blend = [&](int a, int b, float x) {
      ImVec4 q = ImGui::ColorConvertU32ToFloat4(rgb(c[a])),
             p = ImGui::ColorConvertU32ToFloat4(rgb(c[b]));
      return ImGui::ColorConvertFloat4ToU32(
          {q.x + (p.x - q.x) * x, q.y + (p.y - q.y) * x, q.z + (p.z - q.z) * x, 1});
    };
    const int steps = 160;
    auto uv = ImGui::GetFontTexUvWhitePixel();
    d->PrimReserve(steps * 6, steps * 4);
    for (int k = 0; k < steps; k++) {
      float a = k / float(steps), b = (k + 1) / float(steps), x = r.x + a * r.w,
            z = r.x + b * r.w;
      ImDrawIdx i = (ImDrawIdx)d->_VtxCurrentIdx;
      for (int n : {0, 1, 2, 0, 2, 3})
        d->PrimWriteIdx(i + n);
      d->PrimWriteVtx({x, edge(a)}, uv, blend(0, 1, a));
      d->PrimWriteVtx({z, edge(b)}, uv, blend(0, 1, b));
      d->PrimWriteVtx({z, r.y + r.h * 1.22f}, uv, blend(2, 3, b));
      d->PrimWriteVtx({x, r.y + r.h * 1.22f}, uv, blend(2, 3, a));
    }
  }
}
namespace {
void transport(Context &u, Rect bar, bool &playing, int &track) {
  for (int k = -1; k < 2; k++) {
    float x = bar.x + bar.w / 2 + k * bar.w * .307f, y = bar.y + bar.h / 2;
    ImGui::PushID(k);
    auto h = u.hit("playback", {x - 23, y - 23, 46, 46}, "button",
                   k < 0     ? "Previous"
                   : k > 0   ? "Next"
                   : playing ? "Pause"
                             : "Play");
    ImGui::PopID();
    if (h.clicked) {
      if (k)
        track = (track + k + 5) % 5;
      else
        playing = !playing;
    }
    auto ink = u.theme.dark ? rgb(0xffffff) : rgb(0x171322);
    if (h.over)
      u.draw->AddCircleFilled({x, y}, 21, rgb(0xffffff, h.down ? 130 : 65));
    const char *name = k < 0     ? "backward.fill"
                       : k > 0   ? "forward.fill"
                       : playing ? "pause.fill"
                                 : "play.fill";
    float side = k ? 30.f : 36.f;
    icons().draw(u, name, {x - side / 2, y - side / 2, side, side}, ink);
  }
}
struct Optics {
  int bg = 0, stage = 0, shape = 0, track = 0;
  bool playing = true, tint = false;
  float blur = .125f, lens = .55f, rim = .5f, shadow = .38f, gap = .62f, radius = .95f;
  double t = 0;
  ImVec2 offset{};
};
} // namespace
void opticsLab(Context &u, Rect r) {
  static Optics opt;
  float h = std::clamp(r.h - 284.f, 203.f, 393.f);
  Rect hero{r.x, r.y, r.w, h};
  auto d = u.draw;
  if (opt.playing && !u.theme.reduceMotion)
    opt.t += u.delta;
  d->PushClipRect(hero.min(), hero.max(), true);
  switch (opt.bg) {
  case 0:
    landscape(u, hero, opt.t + opt.track * 3);
    break;
  case 1:
    u.checker(hero, 22);
    break;
  case 2:
    u.fill(hero, u.theme.dark ? rgb(0x1a1a1c) : rgb(0xffffff));
    for (int i = 0; i < 12; i++)
      u.text(
          {r.x, r.y + 25 * i, r.w, 25},
          "The quick brown fox jumps over the lazy dog.   0123456789   Aa  Bb  Cc  Dd  Ee  Ff",
          19);
    break;
  case 3:
    u.fill(hero, rgb(0xffffff));
    for (float x = 0; x < r.w; x += 4)
      u.fill({r.x + x, r.y, 2, h}, rgb(0));
    break;
  case 4:
    u.fill(hero, u.theme.accent);
    break;
  case 6:
    photograph(d, hero.min(), hero.max(), false);
    break;
  default:
    u.fill(hero, rgb(0x121628));
    for (int i = 0; i < 11; i++)
      d->AddCircleFilled({r.x + r.w * .5f + float(std::sin(i * 3.7 + opt.t * .45)) * r.w * .46f,
                          r.y + h * .5f + float(std::cos(i + opt.t)) * h * .4f},
                         22 + (i % 4) * 11, rgb(accents[i % 8].srgb), 56);
  }
  float cx = r.x + r.w / 2, cy = r.y + h * .5f;
  auto morph = u.animate(ImGui::GetID("morph"), opt.shape == 1);
  auto x = cx - 112 - 46 * morph, y = cy - 36;
  Glass g{x, y, 224, 72, 10 + 26 * opt.radius};
  g.blur = opt.blur * 32;
  g.lens = opt.lens * 80;
  g.rim = opt.rim * 2;
  g.shadow = opt.shadow * .3f;
  g.debug = opt.stage;
  if (opt.tint) {
    auto tint = ImGui::ColorConvertU32ToFloat4(u.theme.accent);
    g.tint[0] = tint.x;
    g.tint[1] = tint.y;
    g.tint[2] = tint.z;
    g.tint[3] = .35;
  }
  if (morph > .03f) {
    g.x2 = x + 224 + opt.gap * 105 - 38;
    g.y2 = y + 36 - 36 * morph;
    g.w2 = g.h2 = 72 * morph;
    g.radius2 = g.w2 * .5f;
    g.merge = 46;
  }
  const bool canPress = u.pointerAvailable("deform");
  g.press = u.animate(ImGui::GetID("deform"),
                      canPress && ImGui::IsMouseDown(0) &&
                          ImGui::IsMouseHoveringRect({x, y}, {x + 224, y + 72}));
  u.glass(g);
  u.onGlass(ImGui::GetID("deform"));
  if (!opt.stage)
    transport(u, {x, y, 224, 72}, opt.playing, opt.track);
  if (opt.shape == 2) {
    Glass front = g;
    front.x = cx + opt.gap * 220 - 85;
    front.y = cy - 12;
    front.w = 147;
    front.h = 64;
    front.w2 = front.h2 = 0;
    front.radius = 24;
    u.glass(front);
    if (!opt.stage)
      strong(u, {front.x, front.y, 147, 64}, "Layer 2", 15, 0, true);
  }
  d->PopClipRect();
  // Match the inspector canvas cutout using a rounded outside stroke.
  u.outline(hero.inset(-10), rgb(u.theme.dark ? 0x1c1c1e : 0xf6f6f8), 25, 21);
  auto top = r.y + h + 15;
  u.menu("backdrop", {r.x, top, 150, 26},
         {"Waves", "Checkerboard", "Text", "Fine stripes", "Solid accent", "Moving lights",
          "Photograph"},
         opt.bg);
  segments(u, "shape", {cx - 142, top, 284, 26}, {"Single", "Merge", "Overlap"}, opt.shape);
  if (u.button("reset", {r.x + r.w - 72, top, 72, 26}, "Reset"))
    opt = Optics{};
  float left = r.x, right = r.x + r.w / 2 + 9, w = r.w / 2 - 9;
  top += 55;
  strong(u, {left, top, w, 22}, "Optics");
  strong(u, {right, top, w, 22}, "Material");
  top += 29;
  float row = std::min(47.f, (r.y + r.h - top) / 4);
  for (auto x2 : {left, right})
    group(u, {x2, top, w, row * 4});
  auto control = [&](float x, int i, const char *name, float &v) {
    float y = top + i * row;
    setting(u, {x, y, w, row}, name, i == 3);
    float width = std::min(w - 148.f, 183.f);
    slider(u, name, {x + w - width - 18, y + row * .5f - 8, width, 16}, v);
  };
  control(left, 0, "Refraction", opt.lens);
  control(left, 1, "Blur", opt.blur);
  control(left, 2, "Rim light", opt.rim);
  control(left, 3, "Shadow", opt.shadow);
  control(right, 0, "Corner radius", opt.radius);
  if (opt.shape)
    control(right, 1, "Separation", opt.gap);
  else {
    setting(u, {right, top + row, w, row}, "Play backdrop");
    u.toggle("play", {right + w - 70, top + row * 1.5f - 12, 54, 24}, opt.playing);
  }
  setting(u, {right, top + row * 2, w, row}, "Accent tint");
  u.toggle("tint", {right + w - 70, top + row * 2.5f - 12, 54, 24}, opt.tint);
  setting(u, {right, top + row * 3, w, row}, "Render stage", true);
  u.menu("debug", {right + w - 161, top + row * 3.5f - 12, 145, 24},
         {"Composite", "Backdrop", "Coverage", "Displacement", "Scattering", "Rim"}, opt.stage);
}
