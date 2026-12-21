#pragma once
struct ImFontAtlas;
namespace MacUI {
// Before adding scalable font sources, enable each source's optical size axis.
void useOpticalSizes(ImFontAtlas *);
#ifdef MACUI_CORETEXT
// Register before adding other sources. Fonts[0] is regular, Fonts[1] is bold.
// Keep all registered variants together for the lifetime of the atlas.
void addSystemFonts(ImFontAtlas *);
#endif
} // namespace MacUI
