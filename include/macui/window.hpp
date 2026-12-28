#pragma once
#include "views.hpp"
#include <span>

namespace MacUI {
// In-canvas window. Geometry is in points, relative to the containing desktop.
struct Window {
  Rect frame{};
  bool visible = true, minimized = false, zoomed = false;
};
enum class WindowAction { None, Close, Minimize, Zoom, Restore, Move, Resize };
// First red button center, in screen points. Decorative lights register no input.
WindowAction trafficLights(Context &, const char *id, ImVec2 first, bool zoomed = false,
                           bool interactive = true);
struct WindowLayout {
  WindowAction action = WindowAction::None;
  Rect toolbar{}, content{};
};
WindowLayout window(Context &, const char *id, Rect desktop, Window &, const std::string &title,
                    bool unified = false, ImVec2 minimum = {320, 200});
struct Menu {
  std::string name;
  std::vector<Command> items;
};
// Flat command groups. Returns a command action or 0. Use commands() for nested
// menus.
int menuBar(Context &, const char *id, Rect, std::span<const Menu>);
enum class Tool { Back, Forward, Up, List, Grid, Sidebar };
bool toolbarButton(Context &, const char *id, Rect, Tool, bool enabled = true,
                   bool selected = false);

// Two independent buttons in one capsule. The caller owns navigation history.
// Use 73 x 36 points for the regular size. A glass callback enables live sampling.
enum class NavigationAction { None, Back, Forward };
NavigationAction navigation(Context &, const char *id, Rect bounds, bool canBack,
                            bool canForward);

// A caller-owned tree. Keys are opaque, unique and nonempty. Empty parent =
// root. No filesystem operations. Pass the selected key to the host's open
// callback.
struct FileItem {
  std::string key, parent, name, kind;
  bool folder = false;
};
struct FileSelection {
  std::string directory, selected, filter;
  std::vector<std::string> back, forward;
  ScrollState scroll;
  bool grid = false;
};
enum class FileAction { Open, Cancel };
using FileHandler = std::function<void(FileAction, const std::string &)>;
// Requires at least 460x220 points. Pass a callback that can handle Cancel with
// an empty key.
void fileChooser(Context &, const char *id, Rect, FileSelection &, std::span<const FileItem>,
                 const FileHandler &);
} // namespace MacUI
