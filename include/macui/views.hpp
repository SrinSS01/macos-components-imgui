#pragma once
#include "ui.hpp"
#include <functional>
namespace MacUI {
struct Command {
  std::string label, shortcut;
  int action = 0;
  bool checked = false, disabled = false;
  std::vector<Command> children;
};
// Empty labels are separators. Reserve action 0 for no selection.
int commands(Context &, const char *, Rect, const std::vector<Command> &,
             bool contextMenu = false);
enum class Presentation { Alert, Sheet, Panel, Confirmation, Information };
int dialog(Context &, const char *, bool &open, Presentation, const std::string &title,
           const std::string &message, const std::string &confirm);
bool disclosure(Context &, const char *, Rect, bool &);
void separator(Context &, Rect);
void badge(Context &, Rect, const std::string &);
void group(Context &, Rect);
void groupBox(Context &, Rect, const std::string &title);
void tooltip(Context &, Rect, const std::string &);
void notice(Context &, Rect, const std::string &, const std::string &);
bool divider(Context &, const char *, Rect, float &width, float min, float max);
struct ScrollState {
  float y = 0;
  double velocity = 0;
};
void scroll(Context &, const char *, Rect, float contentHeight, ScrollState &,
            const std::function<void(float)> &);
struct Row {
  std::string title, detail;
  int level = 0;
  bool expanded = false;
};
bool table(Context &, const char *, Rect, std::vector<Row> &, int &selection, ScrollState &,
           bool reorder = false);
bool tabs(Context &, const char *, Rect, const std::vector<std::string> &, int &,
          bool path = false);
bool collection(Context &, const char *, Rect, const std::vector<std::string> &, int &selection,
                int columns = 3);
} // namespace MacUI
