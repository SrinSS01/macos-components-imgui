#pragma once
#include "ui.hpp"

namespace MacUI {
// Gregorian date, year 1..9999. Time stored as local 24-hour components.
// Rendered in the capture's month/day/year, 12-hour locale.
bool datePicker(Context &, const char *id, Rect, int &year, int &month, int &day);
bool timePicker(Context &, const char *id, Rect, int &hour, int &minute, int &second);
bool colorPicker(Context &, const char *id, Rect, Color &);
bool combo(Context &, const char *id, Rect, std::string &, const std::vector<std::string> &);
} // namespace MacUI
