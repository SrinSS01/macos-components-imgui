#include "studio.hpp"
#include <utility>
#include <macui/player.hpp>
#include <SDL3/SDL.h>
#ifdef MACUI_FFMPEG
#include "movie.hpp"
#include <mutex>
#endif

namespace {
Player demo() {
  Player p;
  p.duration = 120;
  p.position = 36;
  p.title = "Evening Passage";
  p.subtitle = "S1, E1 · The Crossing";
  p.hasCaptions = true;
  p.subtitleTracks = {"English", "French", "Spanish"};
  return p;
}
Player state = demo();
std::string problem;
#ifdef MACUI_FFMPEG
std::unique_ptr<Movie> movie;
std::mutex dialogLock;
std::string selection;
void SDLCALL chosen(void *, const char *const *files, int) {
  std::lock_guard lock(dialogLock);
  if (files && *files)
    selection = *files;
}
#endif

// Window chrome belongs to the host. Use the same edge in the showcase and
// in the full-window comparison. Embedded overlays never draw a second frame.
void movieBorder(Context &u, Rect r, float radius) {
  u.outline(r, rgb(0xffffff, 51), radius, 1);
  u.fill({r.x + radius, r.y, r.w - 2 * radius, 1}, rgb(0xffffff, 26));
}

Rect fitMovie(Rect r, float aspect) {
  float w = std::min(r.w, r.h * aspect), h = w / aspect;
  return {r.x + (r.w - w) * .5f, r.y + (r.h - h) * .5f, w, h};
}
// Original silent landscape. All motion derives from the media clock, including
// the wavelets, reflections, parallax, boat and birds. No external assets.
void passage(ImDrawList *d, Rect r, float t) {
  d->PushClipRect(r.min(), r.max(), true);
  float k = r.w / 960;
  auto pt = [&](float x, float y) { return ImVec2{r.x + x * k, r.y + y * k}; };
  auto band = [&](float top, float bottom, int a, int b) {
    d->AddRectFilledMultiColor(pt(0, top), pt(960, bottom), rgb(a), rgb(a), rgb(b), rgb(b));
  };
  band(0, 178, 0x27599a, 0xd47ea4);
  band(178, 337, 0xd47ea4, 0xffcd82);
  band(337, 540, 0xde8b8b, 0x143d66);
  float sun = 672 - 1.2f * t, sy = 178 + t * .96f;
  for (int i = 56; i >= 0; i--)
    d->AddCircleFilled(pt(sun, sy), (58 + i * 3) * k, rgb(0xffb555, 4), 80);
  d->AddCircleFilled(pt(sun, sy), 58 * k, rgb(0xfff2c0), 80);
  auto random = [](unsigned seed) {
    seed = (seed ^ (seed >> 16)) * 0x45d9f3bU;
    seed = (seed ^ (seed >> 16)) * 0x45d9f3bU;
    seed ^= seed >> 16;
    return float((seed * 2654435761U) >> 8) / 16777216.f;
  };
  for (int i = 0; i < 55; ++i) {
    float x = std::fmod(1280 * random(i + 4) + t * (1 + random(i * 9)), 1280.f) - 160,
          y = 70 + random(i + 901) * 168;
    d->AddEllipseFilled(pt(x, y),
                        {k * (10 + 120 * random(i + 7)), k * (.4f + random(9 * i) * 2)},
                        rgb(0xffdeb2, 38));
  }
  // Distant, reflected ridges fall away at the mouth of the inlet.
  for (int j = 0; j < 4; ++j) {
    constexpr unsigned palette[] = {0xa85f85, 0x694d80, 0x334772, 0x153559};
    auto ridge = [&](float x) {
      float a = x + (j + 1) * t * .32f;
      float shore = std::min(1.f, std::abs((x - 555) / 530));
      float h = 60 + shore * 115 - 39 * j + 38 * std::sin(.014f * a + j * 4) +
                16 * std::sin(a * .039f + j);
      for (float f : {.086f, .157f, .39f, .79f})
        h += .57f * std::sin(f * a + j * 12) / f;
      return 337 - std::max(0.f, h);
    };
    const auto flags = d->Flags;
    d->Flags &= ~ImDrawListFlags_AntiAliasedFill;
    for (int x = 0; x < 960; x += 4) {
      float a = ridge(x), b = ridge(x + 4);
      if (a == 337 && b == 337)
        continue;
      d->AddQuadFilled(pt(x, a), pt(x + 4, b), pt(x + 4, 338), pt(x, 338), rgb(palette[j]));
      d->AddQuadFilled(pt(x, 337), pt(x + 4, 337), pt(x + 4, 337 + (337 - b) * .62f),
                       pt(x, 337 + (337 - a) * .62f), rgb(palette[j], 145));
    }
    d->Flags = flags;
    for (int x = 0; x <= 960; x += 4)
      d->PathLineTo(pt(x, ridge(x)));
    d->PathStroke(rgb(palette[j]), 1.f);
  }
  for (int i = 1; i < 940; ++i) {
    float y = 203 * random(i + 8), x = 960 * random(i + 950) + 6 * std::sin(t * 1.6f + y);
    float length = 3 + random(i + 100) * (16 + .16f * y);
    bool bright = std::abs(x - sun) < (78 - y * .2f) * random(i * 17);
    d->AddLine(pt(x, 337 + y), pt(x + length, 337 + y),
               bright ? rgb(0xffdea0, 170) : rgb(0xc8d7ff, 34), k * (1 + y / 170));
  }
  float x = 184 + 5 * t, y = 420 + 2 * std::sin(t * 1.8f);
  d->AddLine(pt(x - 135, y - 2), pt(x + 29, y - 2), rgb(0xffcebd, 125), 2 * k);
  d->AddQuadFilled(pt(x - 43, y - 9), pt(x + 48, y - 9), pt(x + 33, y), pt(x - 34, y),
                   rgb(0x132544));
  d->AddTriangleFilled(pt(x, y - 122), pt(x, y - 15), pt(x - 39, y - 15), rgb(0xffead2));
  d->AddTriangleFilled(pt(x + 4, y - 103), pt(x + 37, y - 15), pt(x + 4, y - 15),
                       rgb(0xffaf75));
  d->AddLine(pt(x + 1, y - 126), pt(x + 1, y - 9), rgb(0x292948), 2 * k);
  for (int i = 0; i < 26; ++i) {
    float w = 39 - i * 1.45f, drift = 5 * std::sin(i + t * 3);
    d->AddLine(pt(x - w + drift, y + 4 + i * 3), pt(x + w + drift, y + 4 + i * 3),
               rgb(0xfac799, 78 - i * 3), 2 * k);
  }
  for (int i = 0; i < 7; ++i) {
    float bx = std::fmod(150 + 8 * t - 23 * i + 1100, 1100.f) - 60,
          by = 118 + std::abs(i - 3) * 9 + std::sin(i + 2 * t) * 3;
    for (float dir : {-1.f, 1.f})
      d->AddBezierQuadratic(pt(bx, by), pt(bx + dir * 3, by - 5),
                            pt(bx + dir * 9, by - 4 + 3 * std::sin(i + 4 * t)), rgb(0x2b3155),
                            k * 1.7f);
  }
  d->PopClipRect();
}
} // namespace

void App::pollVideo() {
#ifdef MACUI_FFMPEG
  std::lock_guard lock(dialogLock);
  if (!selection.empty())
    videoPath = std::exchange(selection, {});
#endif
}
void App::suspendPlayer() {
  state.scrubbing = false;
  if (!state.playing)
    return;
  state.playing = false;
#ifdef MACUI_FFMPEG
  if (movie)
    movie->update(state.position, false, state.rate, 0);
#endif
}
void releasePlayer() {
#ifdef MACUI_FFMPEG
  movie.reset();
#endif
  state = demo();
  problem.clear();
}
void App::playerPage(Context &u, Rect r) {
  if (!playerReference.empty()) {
    state = demo();
    if (playerReference == "tv" || playerReference == "tv-wide") {
      state.titleFont = ImGui::GetIO().Fonts->Fonts[1];
      // Static comparison at the supplied TV window's native raster.
      if (playerReference == "tv-wide") {
        state.title = "Big Beasts";
        state.subtitle = "S1, E1 · The Grey Whale";
        state.position = 5;
        // Non-playing metadata fixture. Only the first page was captured.
        state.captionsEnabled = true;
        state.subtitleTracks = {"English", "Arabic", "Bulgarian", "Cantonese, Traditional",
                                "Chinese, Simplified", "Chinese, Traditional", "Czech",
                                "Danish", "Dutch", "Estonian"};
        state.audioTracks = {"Original: English", "Original: English AD", "French (Canada)",
                             "French (Canada) AD", "French (France)", "French (France) AD",
                             "German", "German AD"};
      } else {
        state.position = 7;
      }
      state.duration = 1871;
      u.fill(r, rgb(0));
      videoControls(u, "video", r, state);
      movieBorder(u, r, 16);
      return;
    }
    state.style = PlayerStyle::Inline;
    state.volume = .65f;
    state.poster = playerReference == "poster";
    state.playing = playerReference == "playing";
    if (state.playing)
      state.position = 36.293030495;
    u.fill(r, rgb(0x46698d));
    videoControls(u, "video", r, state);
    return;
  }
  if (!videoPath.empty()) {
    releasePlayer();
#ifdef MACUI_FFMPEG
    auto source = std::make_unique<Movie>();
    if (source->open(videoPath)) {
      state.position = 0;
      state.duration = source->duration();
      state.showVolume = source->hasAudio();
      state.poster = true;
      state.audioTracks = source->audioTracks();
      state.audioTrack = source->audioTrack();
      state.subtitleTracks = source->subtitleTracks();
      state.hasCaptions = !state.subtitleTracks.empty();
      state.captionsEnabled = state.hasCaptions;
      state.subtitle.clear();
      state.title = videoPath.substr(videoPath.find_last_of("/\\") + 1);
      movie = std::move(source);
    } else
      problem = source->error();
#else
    problem = "Local movies require a build with FFmpeg.";
#endif
    if (!problem.empty())
      std::fprintf(stderr, "%s\n", problem.c_str());
    videoPath.clear();
  }
  state.advance(u.delta);
  state.titleFont = ImGui::GetIO().Fonts->Fonts[1];
#ifdef MACUI_FFMPEG
  if (movie) {
    if (state.audioTrack != movie->audioTrack() && !movie->selectAudio(state.audioTrack)) {
      state.audioTrack = movie->audioTrack();
      problem = "Could not switch audio tracks.";
    }
    int index = state.subtitleTrack < 0 ? movie->defaultSubtitleTrack() : state.subtitleTrack;
    state.caption = state.captionsEnabled && index >= 0
                        ? movie->subtitleAt(index, state.position)
                        : std::string{};
  } else
#endif
  {
    constexpr const char *cues[][3] = {
        {"Birds drift over the mountains.", "A sailboat crosses the lake.",
         "The sun sets behind the ridge."},
        {"Des oiseaux survolent les montagnes.", "Un voilier traverse le lac.",
         "Le soleil se couche derrière la crête."},
        {"Unas aves sobrevuelan las montañas.", "Un velero cruza el lago.",
         "El sol se pone tras la montaña."}};
    state.caption = cues[std::clamp(state.subtitleTrack, 0, 2)]
                        [state.position < 30 ? 0 : state.position < 80 ? 1 : 2];
  }
  Rect screen = r;
  if (!expanded) {
    screen = fitMovie({r.x, r.y, r.w, r.h - 84}, 16.f / 9);
    float y = screen.max().y + 16;
    float right = screen.max().x;
#ifdef MACUI_FFMPEG
    right -= movie ? 228 : 122;
#endif
    strong(u, {screen.x, y, std::max(0.f, right - screen.x - 12), 24},
           "Space  Play or pause     ←  →  Skip 10s     F  Full screen", 13);
    std::string info = "Silent demo    ·    Right-click for playback speed and loop";
#ifdef MACUI_FFMPEG
    if (movie) {
      info = std::to_string(movie->width()) + " × " + std::to_string(movie->height()) +
             (movie->hasAudio() ? "    ·    Audio" : "    ·    Silent") +
             "    ·    Drop a movie to replace";
      if (u.button("demo", {screen.max().x - 215, y + 4, 94, 28}, "Show demo"))
        releasePlayer();
    }
    if (u.button("open-video", {screen.max().x - 110, y + 4, 110, 28}, "Open Movie…"))
      SDL_ShowOpenFileDialog(chosen, nullptr, SDL_GetKeyboardFocus(), nullptr, 0, nullptr,
                             false);
#else
    info = "Built-in animation    ·    Install FFmpeg development libraries and rebuild for "
           "local files";
#endif
    u.text({screen.x, y + 36, screen.w, 22}, problem.empty() ? info : problem, 12,
           problem.empty() ? u.theme.muted() : rgb(0xef5b50));
  }
  if (state.closed || state.mini) {
    u.fill(screen, rgb(u.theme.dark ? 0x29292b : 0xe8e8ed), 24);
    float mid = screen.x + screen.w / 2;
    float cy = screen.y + (state.closed ? screen.h / 2 : screen.h * .18f);
    if (u.button("restore", {mid - 76, cy - 15, 152, 30},
                 state.closed ? "Reopen player" : "Restore to full size")) {
      state.closed = state.mini = false;
      state.idle = 0;
    }
    if (state.closed)
      return;
    if (state.mini) {
      float w = std::min({464.f, screen.w - 24, screen.h * .6f * 16 / 9});
      screen = {screen.max().x - w - 12, screen.max().y - w * 9 / 16 - 12, w, w * 9 / 16};
    }
  }
  bool mini = state.mini;
  u.fill(screen, rgb(0));
#ifdef MACUI_FFMPEG
  if (movie) {
    auto pixels = movie->update(state.position, state.playing && !state.scrubbing, state.rate,
                                state.muted ? 0 : state.volume);
    if (!movie->error().empty()) {
      problem = movie->error();
      state.playing = false;
      u.text(screen, problem, 14, rgb(0xffffff), true);
    } else {
      Rect image = fitMovie(screen, float(movie->width()) / movie->height());
      auto tex = videoTexture(pixels, movie->width(), movie->height());
      if (tex != ImTextureID_Invalid)
        u.draw->AddImage(tex, image.min(), image.max());
    }
  } else
#endif
    passage(u.draw, fitMovie(screen, 16.f / 9), float(state.position));
  videoControls(u, "video", screen, state, true);
#ifdef MACUI_FFMPEG
  if (state.closed && movie)
    movie->update(state.position, false, state.rate, 0);
#endif
  if (!expanded && state.style == PlayerStyle::Cinema) {
    // Cover the four corners of both the procedural and decoded video.
    auto bg = mini ? rgb(u.theme.dark ? 0x29292b : 0xe8e8ed)
                   : rgb(u.theme.dark ? 0x1c1c1e : 0xf6f6f8);
    float radius = std::min(mini ? 24.f : 16.f, screen.h / 4);
    for (float dx : {-1.f, 1.f})
      for (float dy : {-1.f, 1.f}) {
        float x = dx > 0 ? screen.x : screen.max().x, y = dy > 0 ? screen.y : screen.max().y;
        ImVec2 last{x, y + dy * radius};
        auto flags = u.draw->Flags;
        u.draw->Flags &= ~ImDrawListFlags_AntiAliasedFill;
        for (int i = 1; i <= 24; i++) {
          float a = i * 1.5707963f / 24;
          ImVec2 next{x + dx * radius * (1 - std::cos(a)), y + dy * radius * (1 - std::sin(a))};
          u.draw->AddTriangleFilled({x, y}, last, next, bg);
          last = next;
        }
        u.draw->Flags = flags;
      }
    movieBorder(u, screen, radius);
  }
  expanded = state.expanded;
}
