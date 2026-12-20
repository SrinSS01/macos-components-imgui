#pragma once
struct ImFontAtlas;
namespace MacUI {
// Before adding scalable font sources, enable each source's optical size axis.
void useOpticalSizes(ImFontAtlas *);
} // namespace MacUI
