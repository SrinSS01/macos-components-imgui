#pragma once
#include "ui.hpp"

namespace MacUI {
enum class PlayerStyle { Inline, Cinema };

// Persist one state per player. Position and duration are in seconds.
// The host provides frames, audio output and the full-screen presentation.
struct Player {
  double duration = 0, position = 0;
  float volume = 1, rate = 1;
  bool playing = false, muted = false, loop = false;
  bool poster = false, expanded = false, scrubbing = false;
  bool showVolume = true, allowExpand = true;
  bool remaining = false;
  double idle = 0;
  PlayerStyle style = PlayerStyle::Inline;
  // The host presents the smaller frame or removes the video when requested.
  bool mini = false, closed = false;
  void seek(double seconds);
  void advance(double elapsed);
  void togglePlayback();
};

// Paint over the video already submitted at bounds. Does not advance the
// clock. Set shortcuts for the primary player only. All coordinates are points.
void videoControls(Context &, const char *id, Rect bounds, Player &, bool shortcuts = false);
} // namespace MacUI
