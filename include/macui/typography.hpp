#pragma once
struct ImFontAtlas;
namespace MacUI {
// Call once on an empty atlas before the first frame. Fonts[0] is regular and
// Fonts[1] is bold. The default uses Core Text where enabled and Inter elsewhere.
void addDefaultFonts(ImFontAtlas *);
// Use the bundled Inter faces on every platform, including macOS.
void addEmbeddedFonts(ImFontAtlas *);
// Before adding scalable font sources, enable each source's optical size axis.
void useOpticalSizes(ImFontAtlas *);
#ifdef MACUI_CORETEXT
// Register before adding other sources. Fonts[0] is regular, Fonts[1] is bold.
// Keep all registered variants together for the lifetime of the atlas.
void addSystemFonts(ImFontAtlas *);
#endif
} // namespace MacUI
