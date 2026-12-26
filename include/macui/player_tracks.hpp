#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace MacUI {
enum class TrackKind { Subtitles, Audio };

struct TrackOption {
  // Stable, nonempty and unique within this menu, even across reordering.
  std::string id, label;
  bool enabled = true;
};

struct TrackMenu {
  std::string title;
  std::vector<TrackOption> options;
  std::string selectedId; // Empty when nothing is selected.
  std::string emptyLabel; // Optional disabled row for empty lists.
};

// Called on the drawing thread. Keep queries local and nonblocking. A provider
// owns the checked state and may change its list while a popup is visible.
class TrackProvider {
public:
  virtual ~TrackProvider() = default;
  // Returned by value so replacing a live list cannot invalidate the active row.
  virtual TrackMenu menu(TrackKind kind) const = 0;
  // Return false to reject a change and keep the menu open. Copy the ID if
  // the backend needs it beyond this call.
  virtual bool select(TrackKind kind, std::string_view id) = 0;
  // Return the current single-line cue, or empty for off, a gap or host rendering.
  virtual std::string captionAt(double /*seconds*/) { return {}; }
};
} // namespace MacUI
