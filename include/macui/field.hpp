#pragma once
#include "ui.hpp"

namespace MacUI {
// SearchOnGlass lets a prefiltered backdrop show through the field.
enum class Field { Text, Secure, Search, Multiline, Numeric, SearchOnGlass };
// Edits valid UTF-8, returns true when the value changed. Secure fields
// suppress copy, cut and semantic text. The caller owns the plaintext.
bool field(Context &, const char *id, Rect, std::string &value, Field kind = Field::Text,
           const char *placeholder = "");
} // namespace MacUI
