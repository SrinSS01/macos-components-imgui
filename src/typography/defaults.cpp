#include <macui/typography.hpp>
#include <imgui.h>
#include <misc/freetype/imgui_freetype.h>
#include <cstdio>
#include <stdexcept>
#include "macui_inter.hpp"

namespace MacUI {
void addEmbeddedFonts(ImFontAtlas *atlas) {
  if (!atlas->Fonts.empty())
    throw std::invalid_argument("Add MacUI fonts to an empty atlas");
  useOpticalSizes(atlas);
  ImFontConfig config;
  // In the pinned loader Bitmap requests nominal em size instead of
  // fitting the ascender-to-descender span inside the point size.
  config.FontLoaderFlags =
      ImGuiFreeTypeLoaderFlags_LightHinting | ImGuiFreeTypeLoaderFlags_Bitmap;
  // ImGui accepts a mutable buffer because it can take ownership by default.
  // Both static arrays are read-only and outlive every atlas that uses them.
  config.FontDataOwnedByAtlas = false;
  auto add = [&](const char *name, const unsigned char *bytes, int size) {
    std::snprintf(config.Name, sizeof(config.Name), "%s", name);
    if (!atlas->AddFontFromMemoryTTF(const_cast<unsigned char *>(bytes), size, 13, &config))
      throw std::runtime_error("Could not load the embedded Inter fonts");
  };
  add("Inter Regular", interRegular, sizeof interRegular);
  add("Inter Bold", interBold, sizeof interBold);
}

bool isEmbeddedFont(const ImFont *font) {
  if (font->Sources.empty())
    return false;
  const void *data = font->Sources[0]->FontData;
  return data == interRegular || data == interBold;
}

void addDefaultFonts(ImFontAtlas *atlas) {
#ifdef MACUI_CORETEXT
  addSystemFonts(atlas);
#else
  addEmbeddedFonts(atlas);
#endif
}
} // namespace MacUI
