#pragma once
#include "views.hpp"

namespace MacUI {
struct SidebarLayout {
  Rect pane, detail, toggle;
  float fraction;
};

// Keep this state with the host's page selection and scroll offset.
class Sidebar {
public:
  bool expanded = true;
  float width = 226, minimum = 140, maximum = 360, minimumDetail = 320;
  bool extendBackground = true;
  // Flush trailing inspector. The host owns the open/close affordances.
  // detail remains the full host. Glass blocks covered MacUI targets.
  bool trailingOverlay = false;
  // Leftmost toggle origin relative to bounds, including while collapsed.
  ImVec2 toggleOrigin{14, 25};
  // Zero leaves application-level shortcut handling to the caller.
  ImGuiKeyChord shortcut = 0;
  // Call once before the detail view. Set expanded or bind a host shortcut
  // before layout. Width remembers the preferred split when space is limited.
  SidebarLayout layout(Context &, const char *id, Rect bounds);
  // Call after the detail view so the material sees this frame's contents.
  // The callback receives the full, translated pane, already clipped.
  void draw(Context &, const char *id, const SidebarLayout &,
            const std::function<void(Rect)> &navigation, float detailInset = 0);

private:
  void advance(double now, bool snap);
  bool started = false, target = true, dragging = false;
  double origin = 0, start = 1, startVelocity = 0, position = 1, velocity = 0;
  float grab = 0;
  Hit toggleHit{};
  ImGuiID splitter{};
};

// Draw one selectable row. The icon callback receives its center and ink.
bool sidebarItem(Context &, const char *id, Rect, const std::string &title, bool selected,
                 const std::function<void(ImVec2, Color)> &icon = {});
} // namespace MacUI
