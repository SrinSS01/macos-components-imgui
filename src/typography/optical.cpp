// Compile this adapter instead of compiling the upstream FreeType translation
// unit twice. Its FT_Face is private to this pinned Dear ImGui backend.
#include "misc/freetype/imgui_freetype.cpp"
#include FT_MULTIPLE_MASTERS_H
#include <algorithm>
#include <vector>
namespace MacUI {
static bool loadOpticalSize(ImFontAtlas *atlas, ImFontConfig *cfg) {
  if (!ImGui_ImplFreeType_FontSrcInit(atlas, cfg))
    return false;
  auto face = static_cast<ImGui_ImplFreeType_FontSrcData *>(cfg->FontLoaderData)->FtFace;
  if (!FT_HAS_MULTIPLE_MASTERS(face))
    return true;
  FT_MM_Var *axes = nullptr;
  if (FT_Get_MM_Var(face, &axes))
    return true;
  std::vector<FT_Fixed> values(axes->num_axis);
  bool adjust = false;
  for (unsigned i = 0; i < axes->num_axis; ++i) {
    const auto &axis = axes->axis[i];
    values[i] = axis.def;
    if (axis.tag == FT_MAKE_TAG('o', 'p', 's', 'z')) {
      values[i] = std::clamp(FT_Fixed(cfg->SizePixels * 65536.f), axis.minimum, axis.maximum);
      adjust = true;
    }
  }
  FT_Done_MM_Var(face->glyph->library, axes);
  if (adjust && FT_Set_Var_Design_Coordinates(face, values.size(), values.data())) {
    ImGui_ImplFreeType_FontSrcDestroy(atlas, cfg);
    return false;
  }
  return true;
}
// The advance probe compares CoreText and FreeType at the same optical size.
// Apply the mean residual per glyph only to this face and measured size range.
static bool trackedGlyph(ImFontAtlas *atlas, ImFontConfig *src, ImFontBaked *baked, void *data,
                         ImWchar cp, ImFontGlyph *glyph, float *advance) {
  if (!ImGui_ImplFreeType_FontBakedLoadGlyph(atlas, src, baked, data, cp, glyph, advance))
    return false;
  const auto face = static_cast<ImGui_ImplFreeType_FontSrcData *>(src->FontLoaderData)->FtFace;
  // Light hinting grid-fits vertical stems and heights, but FreeType also
  // rounds advance.x to whole pixels. Keep linear metrics so long runs,
  // caret positions and centered labels do not accumulate spacing errors.
  if ((src->FontLoaderFlags & ImGuiFreeTypeLoaderFlags_LightHinting) && FT_IS_SCALABLE(face)) {
    const float density = src->RasterizerDensity * baked->RasterizerDensity;
    float &width = advance ? *advance : glyph->AdvanceX;
    width = face->glyph->linearHoriAdvance / (65536.f * density);
  }
  const auto name = FT_Get_Postscript_Name(face);
  if (name && (strcmp(name, ".SFNS-Regular") == 0 || strncmp(name, "SFNS_", 5) == 0) &&
      baked->Size >= 9 && baked->Size <= 17) {
    constexpr float tracking[] = {.169983f,  .118774f,  .062686f,  -.001221f, -.074896f,
                                  -.150519f, -.231995f, -.315436f, -.434018f};
    auto delta = tracking[int(baked->Size + .5f) - 9];
    if (advance)
      *advance += delta;
    else
      glyph->AdvanceX += delta;
  }
  return true;
}
void useOpticalSizes(ImFontAtlas *atlas) {
  static const ImFontLoader loader = [] {
    auto copy = *ImGuiFreeType::GetFontLoader();
    copy.FontSrcInit = loadOpticalSize;
    copy.FontBakedLoadGlyph = trackedGlyph;
    return copy;
  }();
  atlas->SetFontLoader(&loader);
}
} // namespace MacUI
