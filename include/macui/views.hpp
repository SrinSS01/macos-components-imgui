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
enum class DialogAction { Default, Destructive };
// Submit every frame, including while open is false, to finish the exit fade.
// Returns -1 for cancel, +1 for the action, 0 while idle. Default actions use
// theme.accent. Destructive actions require an explicit activation.
int dialog(Context &, const char *, bool &open, Presentation, const std::string &title,
           const std::string &message, const std::string &confirm,
           DialogAction = DialogAction::Default);
// Interactive, nonmodal rendition inside a host rectangle. The caller owns
// visibility. Only a popup consumes global Return and Escape.
int dialogPreview(Context &, const char *, Rect host, Presentation, const std::string &title,
                  const std::string &message, const std::string &confirm,
                  DialogAction = DialogAction::Default, bool visible = true);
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
enum class HeaderMode { ScrollWithContent, Opaque, Blur };
// Reserve height in the document and include it in contentHeight. The optional
// foreground receives a positioned screen-space rect after the backdrop pass.
struct ScrollHeader {
  float height = 0;
  HeaderMode mode = HeaderMode::Blur;
  Color background = 0; // theme canvas by default
  std::function<void(Rect)> draw;
  // Preserve a glass panel's live color. Leave 4 pt clear at both sides
  // of the document for sampling. Applies to the footer as well.
  bool sidebar = false;
};
// Pinned bottom overlay, using the header's background and blur policy.
// Include its height once at the end of the document.
struct ScrollFooter {
  float height = 0;
  std::function<void(Rect)> draw;
};
void scroll(Context &, const char *, Rect, float contentHeight, ScrollState &,
            const std::function<void(float)> &, const ScrollHeader &header = {},
            const ScrollFooter &footer = {});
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
