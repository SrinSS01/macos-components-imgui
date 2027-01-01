#include <macui/icons.hpp>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include <algorithm>
#include <array>
#include <vector>
#include <unordered_map>
#include <cmath>

namespace MacUI {
namespace {
using Bytes = std::span<const unsigned char>;
constexpr BundledIcon glyphs[] = {
#include "forma/index.inc"
};
#include "forma/heights.inc"
#include "macui_forma.hpp"

static_assert(std::size(glyphs) == 8533);
static_assert(std::size(frameHeight) == std::size(glyphs));
static_assert(std::size(offsets) == size_t(IconWeight::Bold) + 2);
Bytes font(size_t i) {
#ifdef MACUI_HAS_EMBED
  static_assert(sizeof(fontData) == offsets[std::size(offsets) - 1]);
  const auto *data = fontData;
#else
  // Reassemble the C++20 string chunks once. Every FreeType face borrows the
  // same stable backing store, regardless of the number of rendering threads.
  static const auto storage = [] {
    constexpr size_t chunk = sizeof(fontChunks[0]) - 1;
    std::vector<unsigned char> bytes(offsets[std::size(offsets) - 1]);
    for (size_t pos = 0; pos < bytes.size(); pos += chunk)
      std::copy_n(fontChunks[pos / chunk], std::min(chunk, bytes.size() - pos),
                  bytes.data() + pos);
    return bytes;
  }();
  const auto *data = storage.data();
#endif
  return {data + offsets[i], offsets[i + 1] - offsets[i]};
}

// FreeType mutates the glyph slot and transform. Keep faces local to the
// rendering thread and initialize only the weights actually requested.
struct Faces {
  FT_Library library{};
  std::array<FT_Face, size_t(IconWeight::Bold) + 1> loaded{};
  FT_Face get(IconWeight weight) {
    const auto i = size_t(weight);
    if (i >= loaded.size() || (!library && FT_Init_FreeType(&library)))
      return nullptr;
    const auto bytes = font(i);
    if (!loaded[i] &&
        FT_New_Memory_Face(library, bytes.data(), FT_Long(bytes.size()), 0, &loaded[i]))
      return nullptr;
    return loaded[i];
  }
  ~Faces() {
    for (auto face : loaded)
      if (face)
        FT_Done_Face(face);
    if (library)
      FT_Done_FreeType(library);
  }
};
} // namespace

std::span<const BundledIcon> bundledIcons() { return glyphs; }

const BundledIcon *bundledIcon(std::string_view name) {
  if (name.starts_with("forma:"))
    name.remove_prefix(6);
  static const auto names = [] {
    std::unordered_map<std::string_view, const BundledIcon *> result;
    for (auto &icon : glyphs) {
      result.emplace(icon.name, &icon);
      auto aliases = icon.aliases;
      while (!aliases.empty()) {
        auto end = aliases.find('|');
        result.emplace(aliases.substr(0, end), &icon);
        if (end == aliases.npos)
          break;
        aliases.remove_prefix(end + 1);
      }
    }
    // Canonical system names plus the inventory's character and control labels.
    static constexpr std::pair<std::string_view, std::string_view> redirects[] = {
#include "forma/redirects.inc"
        {"Horizontal Ellipsis", "ellipsis"},
        {"Leftwards Arrow", "arrow.left"},
        {"Rightwards Arrow", "arrow.right"},
        {"Sidebar Motion overlapping circles", "circle.overlapping.circles"},
        {"Window resize grip", "window.resize.grip"}};
    for (auto [label, key] : redirects)
      result.emplace(label, result.at(key));
    return result;
  }();
  auto it = names.find(name);
  return it == names.end() ? nullptr : it->second;
}

bool rasterForma(const BundledIcon &icon, IconWeight weight, int pixels, unsigned char *dst,
                 int pitch) {
  static thread_local Faces faces;
  auto face = faces.get(weight);
  // FT_Render_Glyph requires an active pixel size even when the outline
  // was loaded unscaled to preserve the reference canvas transform.
  if (!face || FT_Set_Pixel_Sizes(face, 0, pixels))
    return false;
  const auto index = FT_Get_Char_Index(face, icon.code);
  if (!index)
    return false;
  auto glyph = face->glyph;
  if (face->units_per_EM != 6000 ||
      FT_Load_Glyph(face, index, FT_LOAD_NO_SCALE | FT_LOAD_NO_BITMAP))
    return false;
  // Forma 2 has 250 font units per point at the 24 pt reference size.
  // Preserve the advance and the measured vertical padding of tall icons.
  const auto height = frameHeight[&icon - glyphs][size_t(weight)];
  const auto frame = std::max<FT_Pos>(glyph->metrics.horiAdvance, height * 250);
  const double scale = pixels * 64. / frame;
  const FT_Fixed factor = std::lround(scale * 65536.);
  FT_Matrix transform{factor, 0, 0, factor};
  FT_Outline_Transform(&glyph->outline, &transform);
  FT_Vector offset{FT_Pos(std::lround(pixels * 32 - glyph->metrics.horiAdvance * scale / 2)),
                   FT_Pos(std::lround(-pixels * 32 - 2100 * scale))};
  FT_Outline_Translate(&glyph->outline, offset.x, offset.y);
  if (FT_Render_Glyph(glyph, FT_RENDER_MODE_NORMAL))
    return false;
  const auto &bitmap = glyph->bitmap;
  int left = glyph->bitmap_left, top = -glyph->bitmap_top;
  if (!bitmap.buffer || bitmap.pixel_mode != FT_PIXEL_MODE_GRAY || left < 0 || top < 0 ||
      left + int(bitmap.width) > pixels || top + int(bitmap.rows) > pixels)
    return false;
  bool any = false;
  for (int y = 0; y < pixels; ++y) {
    auto *row = dst + y * pitch;
    const auto *src =
        unsigned(y - top) < bitmap.rows ? bitmap.buffer + (y - top) * bitmap.pitch : nullptr;
    for (int x = 0; x < pixels; ++x) {
      row[0] = row[1] = row[2] = 255;
      row[3] = src && unsigned(x - left) < bitmap.width ? src[x - left] : 0;
      any |= row[3] != 0;
      row += 4;
    }
  }
  return any;
}
} // namespace MacUI
