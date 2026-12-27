#include "studio.hpp"

namespace {
struct Release {
  const char *title, *artist, *genre, *duration;
  unsigned sky, base, ink;
};

constexpr Release releases[] = {
    {"Marigold Hour", "Nell & The Arches", "Indie Pop", "3:45", 0xe92a65, 0xff913d, 0xfff2a0},
    {"Soft Geometry", "Tidal Mode", "Electronic", "4:08", 0x1433cc, 0x469aff, 0x7dfff5},
    {"Citrus Club", "The Night Garden", "Jazz", "3:26", 0xe9ed57, 0xf9aa36, 0x293829},
    {"Violet Resonance", "Mara Vale", "Ambient", "5:17", 0x351d70, 0xbb59f1, 0xffbbec},
    {"Stillwater", "Finch Assembly", "Alternative", "4:23", 0x015952, 0x49d997, 0xeeffbd},
    {"Out of Phase", "Elio Parc", "Electronic", "3:14", 0xdd2d23, 0xff793c, 0xffdfbc},
    {"Night Train Home", "Hazel & Moss", "Folk", "3:52", 0x22406e, 0x80aedb, 0xffefbb},
    {"In the Afterlight", "South of June", "Pop", "4:31", 0xce3260, 0xffb5ab, 0xfff7db},
    {"Long Shadows", "Pavel Fields", "Jazz", "4:45", 0x4025bb, 0xe671bd, 0xffeb84},
    {"Signal Bloom", "Tidal Mode", "Electronic", "3:39", 0x102e62, 0x00afaa, 0x94ffd5},
    {"Stone & Sage", "The Night Garden", "Acoustic", "3:23", 0xf2aa85, 0xffdcbc, 0x5b3026},
    {"Passing Trains", "Mara Vale", "Ambient", "6:06", 0x19336e, 0x7659d0, 0xa1e7ff},
    {"Lantern Island", "Vega Bell", "Indie Pop", "4:15", 0x942935, 0xfd592c, 0xffc649},
    {"Northbound", "Hazel & Moss", "Folk", "3:59", 0x256586, 0x6dd5ad, 0xfcfdb1},
    {"Tinted Windows", "Finch Assembly", "Alternative", "3:20", 0x74225c, 0xc75691, 0xf8b7ff},
    {"Lemon Ice", "South of June", "Pop", "2:49", 0x323480, 0x7586e3, 0xf6ff6b},
};

// Original miniature prints. The scroll effect receives their actual pixels, including
// the fine lines and saturated edges that make the change in sharpness visible.
void cover(Context &u, Rect r, int index, Color background) {
  const auto &art = releases[index];
  auto d = u.draw;
  const ImVec2 center{r.x + 32, r.y + 32};
  const Color ink = rgb(art.ink);
  d->AddRectFilledMultiColor(r.min(), r.max(), rgb(art.sky), rgb(art.sky), rgb(art.base),
                             rgb(art.base));
  switch (index % 4) {
  case 0:
    d->AddCircleFilled({center.x, center.y - 3}, 22, ink, 48);
    for (int i = 0; i < 7; ++i)
      u.fill({r.x, center.y + i * 4.f, r.w, i * .45f + 1}, rgb(art.base));
    break;
  case 1:
    for (int i = 0; i < 14; ++i) {
      float a = i * (6.2831853f / 14);
      d->AddCircleFilled({center.x + 15 * std::cos(a), center.y + 15 * std::sin(a)}, 12,
                         rgb(art.ink, 65), 32);
    }
    d->AddCircleFilled(center, 5, ink, 20);
    break;
  case 2:
    d->AddCircleFilled(center, 25, ink, 48);
    for (int i = 11; i < 25; i += 3)
      d->AddCircle(center, float(i), rgb(art.base, 95), 48, 1);
    d->AddCircleFilled(center, 8, rgb(art.sky));
    d->AddCircleFilled(center, 2, ink);
    break;
  case 3:
    for (int i = 0; i < 10; ++i) {
      float t = i * 2.f;
      d->AddBezierCubic({r.x, center.y + 4 + t}, {center.x, r.y - 18 + t},
                        {center.x, r.max().y - t}, {r.max().x, center.y - 23 + t}, ink, 1.4f);
    }
    break;
  }
  u.outline(r.inset(-3), background, 11, 7);
  u.outline(r, rgb(0, 22), 8);
}

void saveButton(Context &u, Rect button, int index, bool interactive) {
  static bool saved[std::size(releases)]{};
  Hit hit{};
  if (interactive) {
    ImGui::PushID(index);
    std::string label = std::string(saved[index] ? "Remove " : "Save ") + releases[index].title;
    hit = u.hit("save", button, "button", label.c_str());
    if (hit.clicked)
      saved[index] = !saved[index];
    ImGui::PopID();
  }
  auto d = u.draw;
  ImVec2 p{button.x + 16, button.y + 16};
  const auto accent = u.theme.accent;
  const unsigned alpha = hit.down ? 48 : hit.over ? 32 : 16;
  d->AddCircleFilled(p, 13, rgb(u.theme.dark ? 0xffffff : 0, alpha));
  if (saved[index]) {
    d->PathLineTo({p.x - 5, p.y});
    d->PathLineTo({p.x - 1.5f, p.y + 3.5f});
    d->PathLineTo({p.x + 5, p.y - 4});
    d->PathStroke(accent, 2);
  } else {
    d->AddLine({p.x - 5, p.y}, {p.x + 5, p.y}, accent, 2);
    d->AddLine({p.x, p.y - 5}, {p.x, p.y + 5}, accent, 2);
  }
}
} // namespace

void scrollEdgePage(Context &u, Rect detail, const std::function<void(Rect)> &toolbar) {
  static int mode = int(HeaderMode::Blur);
  // Keep these controls reachable even when the toolbar scrolls offscreen.
  const float controls = detail.max().y - 31;
  detail.h -= 58;
  if (detail.h <= 0)
    return;
  static ScrollState state;
  static bool playing = false;
  constexpr float edge = 80, intro = 76, row = 86;
  constexpr float height = edge + intro + row * std::size(releases) + 16;
  const float limit = std::max(0.f, height - detail.h);
  const float right = detail.max().x;
  const float left = detail.x + 28;
  separator(u, {left, detail.max().y, detail.w - 56, 1});
  const float label = detail.w >= 580 ? 64 : 0;
  if (label)
    strong(u, {left, controls, label, 28}, "Header", 13);
  segments(u, "edge-mode", {left + label, controls, std::min(278.f, detail.w - label - 235), 28},
           {"Scroll", "Opaque", "Blur"}, mode);
  if (u.button("play", {right - 192, controls, 86, 28}, playing ? "Pause" : "Play",
               Style::Prominent)) {
    playing = !playing;
    state.velocity = 0;
    if (playing && state.y >= limit)
      state.y = 0;
  }
  if (u.button("top", {right - 96, controls, 68, 28}, "Top")) {
    playing = false;
    state = {};
  }
  const auto behavior = HeaderMode(mode);
  const float fixedHeight = behavior == HeaderMode::ScrollWithContent ? 0 : edge;
  if (ImGui::IsMouseHoveringRect(detail.min(), detail.max()) &&
      (ImGui::GetIO().MouseWheel ||
       (ImGui::IsMouseClicked(0) && ImGui::GetIO().MousePos.y >= detail.y + fixedHeight)))
    playing = false;
  if (playing) {
    state.y = std::min(limit, state.y + float(72 * u.delta));
    if (state.y >= limit)
      playing = false;
  }

  const Color background = rgb(u.theme.dark ? 0x1c1c1e : 0xf6f6f8);
  auto body = [&](float offset) {
    const float x = detail.x + 28, y = detail.y + edge - offset, width = detail.w - 56;
    strong(u, {x, y, width, 34}, "New Releases", 23);
    u.text({x, y + 34, width, 22},
           "Scroll or press Play, then switch header modes to compare them.", 14,
           u.theme.muted());
    separator(u, {x, y + intro - 1, width, 1});
    for (int i = 0; i < int(std::size(releases)); ++i) {
      const float top = y + intro + i * row;
      if (top + row <= detail.y || top >= detail.max().y)
        continue;
      const auto &item = releases[i];
      cover(u, {x, top + 11, 64, 64}, i, background);
      const float titleWidth = width * .58f - 92;
      strong(u, {x + 80, top + 20, titleWidth, 24}, item.title, 16);
      u.text({x + 80, top + 44, titleWidth, 21}, item.artist, 14, u.theme.muted());
      u.text({x + width * .58f, top, width * .42f - 128, row}, item.genre, 14,
             u.theme.muted());
      u.text({right - 155, top, 60, row}, item.duration, 14, u.theme.muted(), true);
      Rect save{right - 60, top + 27, 32, 32};
      saveButton(u, save, i, save.y >= detail.y + fixedHeight);
      if (i + 1 < int(std::size(releases)))
        separator(u, {x + 80, top + row - 1, width - 80, 1});
    }
  };
  MacUI::scroll(u, "detail-gallery", detail, height, state, body,
                ScrollHeader{edge, behavior, background, toolbar});
}

// Replay the chart from reference/measurements/scroll-edge/Edge.swift.
void scrollEdgeProbe(Context &u, Rect detail, int offset) {
  ScrollState position{float(offset)};
  const auto background = rgb(u.theme.dark ? 0x1e1e1e : 0xffffff);
  u.fill(detail, background);
  scroll(u, "probe", detail, 1680, position, [&](float y) {
    constexpr unsigned colors[] = {0, 0xffffff, 0xff0000, 0x00ff00, 0x0000ff, 0x808080};
    for (int i = 0; i < 6; ++i)
      u.fill({detail.x + 144 + 72 * i, 80 - y, 72, 560}, rgb(colors[i]));
    for (int i = 0; i < 4; ++i) {
      int step = 2 << i;
      for (int x = 0; x < 64; x += step)
        u.fill({detail.x + 608 + i * 64 + x, 80 - y, float(step), 560},
               rgb((x / step) % 2 ? 0xffffff : 0));
    }
  }, ScrollHeader{80, HeaderMode::Blur, background, {}});
}
