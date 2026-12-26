#include <macui/player.hpp>
#include <cstdio>
#include <algorithm>
using namespace MacUI;
#define CHECK(expr)                                                                            \
  do {                                                                                         \
    if (!(expr)) {                                                                             \
      std::fprintf(stderr, "Line %d: %s failed\n", __LINE__, #expr);                           \
      return 1;                                                                                \
    }                                                                                          \
  } while (false)
static void capture(const ImDrawList *, const ImDrawCmd *) {}
// An independent host can replace both lists and supply its own policies.
struct HostTracks final : TrackProvider {
  TrackMenu audio{"Mixes", {{"a", "First"}, {"b", "Second"}, {"c", "Unavailable", false}}, "a", {}};
  TrackMenu subs{"Transcript", {}, {}, "No transcript"};
  bool accept = false;
  int requests = 0;
  double lastTime = -1;

  TrackMenu menu(TrackKind kind) const override {
    return kind == TrackKind::Audio ? audio : subs;
  }
  bool select(TrackKind kind, std::string_view id) override {
    ++requests;
    if (accept)
      (kind == TrackKind::Audio ? audio : subs).selectedId = id;
    return accept;
  }
  std::string captionAt(double time) override {
    lastTime = time;
    return subs.selectedId.empty() ? "" : "Selected cue";
  }
};

int main() {
  ImGui::CreateContext();
  auto &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  io.DisplaySize = {900, 540};
  io.DisplayFramebufferScale = {2, 2};
  io.Fonts->AddFontDefault();
  io.Fonts->Build();
  Context u;
  u.theme.reduceMotion = true;
  Player p;
  p.style = PlayerStyle::Inline;
  p.duration = 120;
  p.position = 36;
  p.volume = .65;
  std::vector<Glass> surfaces;
  Rect video{10, 20, 856, 480};
  bool renderer = true;
  double time = 0;
  auto frame = [&](double dt = 1. / 60) {
    time += dt;
    ImGui::NewFrame();
    u.begin(time, renderer ? capture : nullptr);
    videoControls(u, "test", video, p, true);
    u.end();
    ImGui::Render();
    surfaces.clear();
    for (auto *list : ImGui::GetDrawData()->CmdLists)
      for (auto &cmd : list->CmdBuffer)
        if (cmd.UserCallback == capture)
          surfaces.push_back(*static_cast<const Glass *>(cmd.UserCallbackData));
  };
  auto find = [&](const char *name) {
    for (const auto &e : u.semantics)
      if (e.name == name)
        return e.bounds;
    return Rect{};
  };
  auto down = [&](const char *name) {
    auto r = find(name);
    io.AddMousePosEvent(r.x + r.w / 2, r.y + r.h / 2);
    frame();
    io.AddMouseButtonEvent(0, true);
    frame();
  };
  auto up = [&]() {
    io.AddMouseButtonEvent(0, false);
    frame();
    frame();
  };
  auto key = [&](ImGuiKey k) {
    io.AddKeyEvent(k, true);
    frame();
    io.AddKeyEvent(k, false);
    frame();
  };
  frame();
  CHECK(surfaces.size() == 3 && !u.theme.dark);
  CHECK(surfaces[2].media && surfaces[2].x == 126 && surfaces[2].w == 1500 &&
        surfaces[2].clip.offset.x == 20);
  CHECK(find("Timeline").x == 239 && find("Volume").w == 134);
  down("Play");
  CHECK(surfaces.size() == 4 && surfaces.back().press == 1);
  up();
  CHECK(p.playing);
  down("Pause");
  up();
  CHECK(!p.playing);
  down("Forward 15 seconds");
  up();
  CHECK(p.position == 51);
  down("Back 15 seconds");
  up();
  CHECK(p.position == 36);
  down("Timeline");
  CHECK(p.scrubbing && std::abs(p.position - 60) < .2 &&
        surfaces.back().thumb == Thumb::Slider);
  CHECK(surfaces.back().lens > 7 && surfaces.back().scale == 2);
  io.AddMousePosEvent(find("Timeline").x, 470);
  frame();
  CHECK(p.scrubbing && p.position == 0);
  io.AddMousePosEvent(850, 400);
  frame();
  up();
  CHECK(!p.scrubbing && p.position == 120);
  down("Play");
  up();
  CHECK(p.playing && p.position == 0);
  down("Volume");
  CHECK(std::abs(p.volume - .5) < .01);
  io.AddMousePosEvent(find("Volume").x, 49);
  frame();
  CHECK(p.volume == 0);
  // A move and release can arrive in the same frame.
  io.AddMousePosEvent(find("Volume").max().x, 49);
  up();
  CHECK(p.volume == 1);
  down("Mute");
  up();
  CHECK(p.muted);
  down("Unmute");
  up();
  CHECK(!p.muted);
  down("Full screen");
  up();
  CHECK(p.expanded);
  key(ImGuiKey_Escape);
  CHECK(!p.expanded);
  down("Playback options");
  up();
  CHECK(find("1.5×").w > 0);
  down("1.5×");
  up();
  CHECK(p.rate == 1.5f);
  io.AddMousePosEvent(400, 245);
  frame();
  frame(4);
  CHECK(surfaces.empty());
  io.AddMousePosEvent(401, 245);
  frame();
  CHECK(surfaces.size() == 3);
  key(ImGuiKey_Space);
  CHECK(!p.playing);
  p.poster = true;
  frame();
  CHECK(surfaces.size() == 1 && find("Play").w == 60);
  down("Play");
  up();
  CHECK(!p.poster && p.playing);
  u.disabled = true;
  down("Pause");
  up();
  CHECK(p.playing);
  u.disabled = false;
  u.theme.opaque = true;
  frame();
  CHECK(surfaces.empty());
  u.theme.opaque = false;
  renderer = false;
  frame();
  CHECK(surfaces.empty());
  renderer = true;
  io.DisplayFramebufferScale = {1, 1};
  video = {30, 50, 320, 179};
  frame();
  CHECK(find("Timeline").w == 127 && !find("Back 15 seconds").w);
  for (auto &e : u.semantics)
    CHECK(e.bounds.x >= video.x && e.bounds.y >= video.y && e.bounds.max().x <= video.max().x &&
          e.bounds.max().y <= video.max().y);
  for (int fps : {30, 60, 120}) {
    p.position = 0;
    p.rate = 1.5f;
    for (int i = 0; i < fps; i++)
      p.advance(1. / fps);
    CHECK(std::abs(p.position - 1.5) < 1e-8);
  }
  p.seek(119);
  p.loop = true;
  p.advance(2);
  CHECK(p.position == 2 && p.playing);
  p.loop = false;
  p.advance(100);
  CHECK(!p.playing && p.position == 120);
  p = Player{};
  p.duration = 524;
  p.position = 48;
  p.style = PlayerStyle::Cinema;
  video = {32, 44, 464, 260};
  frame();
  CHECK(surfaces.size() == 7 && find("Play").w == 64 && find("Back 10 seconds").w == 48);
  CHECK(find("Close player").x == 40 && find("Picture in picture").max().x == 488);
  CHECK(find("Timeline").x == 87 && find("Timeline").w == 347);
  for (const auto &surface : surfaces)
    CHECK(surface.media && surface.capsule && surface.shadow > 0);
  down("Forward 10 seconds");
  up();
  CHECK(p.position == 58);
  key(ImGuiKey_LeftArrow);
  CHECK(p.position == 48);
  down("Timeline");
  const auto rail = find("Timeline");
  const auto target = (io.MousePos.x - rail.x) / rail.w * p.duration;
  CHECK(p.scrubbing && std::abs(p.position - target) < .001 &&
        surfaces.back().thumb == Thumb::Slider);
  up();
  down("Play");
  up();
  CHECK(p.playing);
  down("Picture in picture");
  up();
  CHECK(p.playing && p.mini && !p.expanded);
  down("Restore player");
  up();
  CHECK(!p.mini && p.playing);
  down("Close player");
  up();
  CHECK(p.closed && !p.playing && surfaces.empty() && u.semantics.empty());
  p.closed = false;
  p.duration = 4100;
  video = {30, 50, 186, 100};
  frame();
  CHECK(find("Play").w == 48 && find("Timeline").w > 0 && !find("Back 10 seconds").w);
  p = Player{};
  p.duration = 1871;
  p.position = 7;
  p.hasCaptions = true;
  p.title = "Evening Passage";
  p.audioTracks = {"Original: English", "Original: English AD", "French (Canada)",
                   "French (Canada) AD", "French (France)", "French (France) AD", "German"};
  p.subtitleTracks = {"English", "Arabic", "Bulgarian", "Cantonese, Traditional",
                      "Chinese, Simplified", "Chinese, Traditional", "Czech", "Danish", "Dutch"};
  video = {10, 20, 856, 480};
  io.AddMousePosEvent(200, 150);
  frame();
  CHECK(p.style == PlayerStyle::Cinema && surfaces.size() == 7);
  CHECK(surfaces[2].mediaTone == Glass::MediaTone::Panel && surfaces[2].x == 677 &&
        surfaces[2].y == 52 && surfaces[2].w == 149 && surfaces[2].h == 34);
  CHECK(surfaces[4].mediaTone == Glass::MediaTone::Transport);
  CHECK(find("Play").w == 96 && find("Back 10 seconds").w == 64);
  CHECK(find("Play").x == 390 && find("Forward 10 seconds").x == 550);
  CHECK(find("Timeline").y == 446 && find("Share").w && find("Subtitles").w);
  down("Volume");
  CHECK(std::abs(p.volume - .5) < .02 && !p.playing);
  io.AddMousePosEvent(794, 68);
  up();
  CHECK(p.volume == 1 && !p.playing);
  down("Mute");
  up();
  CHECK(p.muted);
  key(ImGuiKey_M);
  CHECK(!p.muted);
  // Hover is part of the shared panel, not another displaced glass pass.
  // The extra space between the two circular caps remains clickable.
  auto subsButton = find("Subtitles"), audioButton = find("Audio options");
  CHECK(subsButton.w == 41 && audioButton.w == 40 && subsButton.max().x == audioButton.x);
  for (const auto &button : {subsButton, audioButton, find("Picture in picture"),
                             find("Share"), find("Mute")}) {
    io.AddMousePosEvent(button.x + button.w / 2, button.y + button.h / 2);
    frame();
    CHECK(surfaces.size() == 7);
  }
  for (int side : {-1, 1}) {
    io.AddMousePosEvent(audioButton.x + side, audioButton.y + 18);
    frame();
    io.AddMouseButtonEvent(0, true);
    frame();
    up();
    CHECK(find(side < 0 ? "Auto (Recommended)" : "Original: English").w > 0);
    key(ImGuiKey_Escape);
    frame();
  }
  // At 1x, compare the actual glass panel with the last row's hit/highlight
  // rectangle. Only menus with a scroll indicator need the taller footer.
  auto menuInsets = [&](const char *last, float footer) {
    Rect row = find(last);
    return row.w > 0 && std::any_of(surfaces.begin(), surfaces.end(), [&](const Glass &g) {
      return g.mediaTone == Glass::MediaTone::Menu && row.x - g.x == 5 &&
             g.x + g.w - row.max().x == 5 && g.y + g.h - row.max().y == footer;
    });
  };
  down("Audio options");
  up();
  CHECK(menuInsets("French (France) AD", 25));
  CHECK(find("Original: English").h == 24 && !find("Loop").w && !find("German").w);
  CHECK(find("French (France) AD").max().x < video.max().x);
  down("More tracks");
  up();
  CHECK(find("German").w && !find("Original: English").w);
  down("French (Canada) AD");
  up();
  CHECK(p.audioTrack == 3 && !p.playing);
  down("Subtitles");
  up();
  CHECK(find("Auto (Recommended)").w == 182 && find("Danish").h == 24);
  CHECK(menuInsets("Danish", 25));
  down("English");
  up();
  CHECK(p.captionsEnabled && p.subtitleTrack == 0);
  down("Subtitles");
  up();
  down("Off");
  up();
  CHECK(!p.captionsEnabled);
  down("Subtitles");
  up();
  down("Auto (Recommended)");
  up();
  CHECK(p.captionsEnabled && p.subtitleTrack == -1);
  io.AddMousePosEvent(230, 200);
  io.AddMouseButtonEvent(1, true);
  frame();
  io.AddMouseButtonEvent(1, false);
  frame();
  CHECK(find("1.25×").w && find("Loop").w);
  down("1.25×");
  up();
  CHECK(p.rate == 1.25f);
  down("Share");
  up();
  CHECK(find("Copy playback time").w);
  key(ImGuiKey_Escape);
  frame();
  down("Timeline");
  CHECK(p.scrubbing && std::abs(p.position - p.duration / 2) < .01);
  io.AddMousePosEvent(780, 430);
  up();
  CHECK(!p.scrubbing && p.position == p.duration);
  down("Play");
  up();
  CHECK(p.playing && !p.position);
  CHECK(find("Full screen").w == 34 && find("Full screen").x > find("Share").max().x);
  down("Full screen");
  up();
  CHECK(p.expanded && p.playing && find("Exit full screen").w == 34);
  down("Exit full screen");
  up();
  CHECK(!p.expanded && p.playing);
  down("Zoom");
  up();
  CHECK(p.expanded);
  key(ImGuiKey_Escape);
  CHECK(!p.expanded);
  down("Picture in picture");
  up();
  CHECK(p.mini && find("Restore player").w);
  down("Full screen");
  up();
  CHECK(!p.mini && p.expanded && p.playing);
  down("Exit full screen");
  up();
  down("Picture in picture");
  up();
  CHECK(p.mini && !p.expanded);
  down("Restore player");
  up();
  CHECK(!p.mini && p.playing);
  down("Minimize");
  up();
  CHECK(p.mini);
  down("Restore player");
  up();
  p.allowExpand = p.showVolume = false;
  frame();
  CHECK(!find("Volume").w && !find("Mute").w && !find("Full screen").w);
  down("Zoom");
  up();
  CHECK(!p.expanded);
  down("Close");
  up();
  CHECK(p.closed && !p.playing && u.semantics.empty());
  p = Player{};
  p.duration = 120;
  p.position = 42;
  p.audioTracks = {"Legacy"};
  auto host = std::make_shared<HostTracks>();
  p.trackProvider = host;
  auto checked = [&](const char *name) {
    return std::any_of(u.semantics.begin(), u.semantics.end(), [&](const Element &e) {
      return e.name == name && e.value == "checked";
    });
  };
  frame();
  down("Audio options");
  up();
  CHECK(checked("First") && !find("Legacy").w && find("Unavailable").w);
  CHECK(menuInsets("Unavailable", 5));
  down("Unavailable");
  up();
  CHECK(host->requests == 0);
  down("Second");
  std::swap(host->audio.options[0], host->audio.options[1]);
  up();
  CHECK(host->requests == 0 && checked("First"));
  down("Second");
  up();
  CHECK(host->requests == 1 && checked("First") && !checked("Second"));
  host->accept = true;
  down("Second");
  up();
  CHECK(host->requests == 2 && host->audio.selectedId == "b" && !find("Second").w);
  down("Audio options");
  up();
  CHECK(checked("Second"));
  key(ImGuiKey_Escape);
  frame();
  down("Subtitles");
  up();
  CHECK(find("No transcript").w && !find("Auto (Recommended)").w);
  CHECK(menuInsets("No transcript", 5));
  down("No transcript");
  up();
  CHECK(host->requests == 2);
  host->subs.options = {{"en", "English"}, {"es", "Spanish"}, {"live", "Commentary"}};
  frame();
  CHECK(find("Commentary").w && !find("No transcript").w);
  CHECK(menuInsets("Commentary", 5));
  down("Commentary");
  up();
  CHECK(host->subs.selectedId == "live" && !p.captionsEnabled && p.audioTrack == 0);
  p.seek(86);
  frame();
  CHECK(host->lastTime == 86);
  p.trackProvider.reset();
  down("Audio options");
  up();
  CHECK(checked("Legacy") && !find("Second").w);
  ImGui::DestroyContext();
}
