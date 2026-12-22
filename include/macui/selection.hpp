#pragma once
#include "macui/ui.hpp"

namespace MacUI {
// state is 0 (off), 1 (on), or 2 (mixed). A radio only changes to 1.
// Rect includes the label. Size the height to the desired indicator diameter.
bool check(Context &, const char *id, Rect, const char *label, int &state, bool radio = false);
// Both slider and progress use normalized values. Slider writes [0,1].
bool slider(Context &, const char *id, Rect, float &value);
inline bool slider(Context &ui, const char *id, float &value) {
  return slider(ui, id, ui.next(ImGui::CalcItemWidth(), 16), value);
}
bool stepper(Context &, const char *id, Rect, int &value);
bool segments(Context &, const char *id, Rect, const std::vector<std::string> &, int &index);
void level(Context &, Rect, float fraction);
void progress(Context &, Rect, float value);
void spinner(Context &, Rect);
} // namespace MacUI
