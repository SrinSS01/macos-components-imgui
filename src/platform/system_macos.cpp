// The system supplies glyph outlines and metrics. Only grayscale coverage
// enters the renderer, through the normal Dear ImGui texture update path.
#include <macui/typography.hpp>
#include <macui/ui.hpp>
#include <imgui_internal.h>
#include <CoreText/CoreText.h>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <vector>

namespace MacUI {
namespace {
// Measured quantization intervals in reference/measurements/font/phase.txt.
// A phase is one cached subpixel position, shared by all strings using a face.
constexpr int phases = 5;
int phaseCount(float pixels) {
  return pixels < 9 ? 5 : pixels < 12 ? 4 : pixels < 17 ? 3 : pixels < 34 ? 2 : 1;
}
CTFontRef face(const ImFontConfig *src, float size) {
  return CTFontCreateUIFontForLanguage(
      (src->FontNo & 1) ? kCTFontUIFontEmphasizedSystem : kCTFontUIFontSystem, size, nullptr);
}

bool glyphFor(CTFontRef f, ImWchar cp, CGGlyph &glyph) {
  UniChar ch = cp;
  return cp <= 0xffff && CTFontGetGlyphsForCharacters(f, &ch, &glyph, 1);
}

bool rasterize(ImFontAtlas *atlas, ImFontConfig *src, ImFontBaked *b, void *data, ImWchar cp,
               ImFontGlyph *out, float *advance) {
  auto f = *static_cast<CTFontRef *>(data);
  CGGlyph glyph;
  if (!glyphFor(f, cp, glyph))
    return false;
  const float width =
      CTFontGetAdvancesForGlyphs(f, kCTFontOrientationHorizontal, &glyph, nullptr, 1);
  if (advance) {
    *advance = width;
    return true;
  }
  out->AdvanceX = width;
  const auto box =
      CTFontGetBoundingRectsForGlyphs(f, kCTFontOrientationHorizontal, &glyph, nullptr, 1);
  if (CGRectIsEmpty(box))
    return true;

  // Round outwards in physical pixels, including the fractional origin.
  const float d = b->RasterizerDensity;
  const int count = phaseCount(b->Size * d);
  // Sample inside the interval to avoid rounding across its boundary.
  const float phase = ((src->FontNo / 2 % phases) % count + .5f) / count;
  const bool lightInk = src->FontNo >= 2 * phases;
  const int x0 = std::floor(CGRectGetMinX(box) * d + phase) - 1;
  const int y0 = std::floor(CGRectGetMinY(box) * d) - 1;
  const int w = std::ceil(CGRectGetMaxX(box) * d + phase) + 1 - x0;
  const int h = std::ceil(CGRectGetMaxY(box) * d) + 1 - y0;
  // Core Graphics smooths light and dark ink differently on opaque RGB.
  // Collapse each neutral rendering to an alpha mask for Vulkan tinting.
  std::vector<unsigned char> mask(w * h);
  std::vector<unsigned char> rgb(w * h * 4, lightInk ? 0 : 255);
  auto space = CGColorSpaceCreateDeviceRGB();
  auto cg = CGBitmapContextCreate(rgb.data(), w, h, 8, w * 4, space, kCGImageAlphaNoneSkipLast);
  CGColorSpaceRelease(space);
  if (!cg)
    return false;
  CGContextSetShouldAntialias(cg, true);
  CGContextSetAllowsFontSmoothing(cg, true);
  CGContextSetShouldSmoothFonts(cg, true);
  CGContextSetAllowsFontSubpixelPositioning(cg, true);
  CGContextSetShouldSubpixelPositionFonts(cg, true);
  CGContextSetShouldSubpixelQuantizeFonts(cg, true);
  if (lightInk)
    CGContextSetRGBFillColor(cg, 1, 1, 1, 1);
  CGContextScaleCTM(cg, d, d);
  CGPoint origin{(phase - x0) / d, -y0 / d};
  CTFontDrawGlyphs(f, &glyph, &origin, 1, cg);
  CGContextRelease(cg);
  for (int i = 0; i < w * h; ++i)
    mask[i] = lightInk ? rgb[4 * i] : 255 - rgb[4 * i];

  const auto id = ImFontAtlasPackAddRect(atlas, w, h);
  if (id == ImFontAtlasRectId_Invalid)
    return false;
  out->PackId = id;
  out->X0 = x0 / d;
  out->X1 = (x0 + w) / d;
  out->Y0 = b->Ascent - (y0 + h) / d;
  out->Y1 = b->Ascent - y0 / d;
  out->Visible = true;
  ImFontAtlasBakedSetFontGlyphBitmap(atlas, b, src, out, ImFontAtlasPackGetRect(atlas, id),
                                     mask.data(), ImTextureFormat_Alpha8, w);
  return true;
}

const ImFontLoader loader = [] {
  ImFontLoader l;
  l.Name = "Core Text";
  l.FontSrcInit = [](ImFontAtlas *, ImFontConfig *src) {
    src->FontLoaderData =
        const_cast<void *>(static_cast<CFTypeRef>(face(src, src->SizePixels)));
    return src->FontLoaderData != nullptr;
  };
  l.FontSrcDestroy = [](ImFontAtlas *, ImFontConfig *src) {
    if (src->FontLoaderData)
      CFRelease(src->FontLoaderData);
    src->FontLoaderData = nullptr;
  };
  l.FontSrcContainsGlyph = [](ImFontAtlas *, ImFontConfig *src, ImWchar cp) {
    CGGlyph glyph;
    return glyphFor(static_cast<CTFontRef>(src->FontLoaderData), cp, glyph);
  };
  l.FontBakedSrcLoaderDataSize = sizeof(CTFontRef);
  l.FontBakedInit = [](ImFontAtlas *, ImFontConfig *src, ImFontBaked *b, void *data) {
    auto f = face(src, b->Size);
    if (!f)
      throw std::runtime_error("Core Text could not create a system face");
    *static_cast<CTFontRef *>(data) = f;
    b->Ascent = std::ceil(CTFontGetAscent(f));
    b->Descent = -std::ceil(CTFontGetDescent(f));
    return true;
  };
  l.FontBakedDestroy = [](ImFontAtlas *, ImFontConfig *, ImFontBaked *, void *data) {
    CFRelease(*static_cast<CTFontRef *>(data));
  };
  l.FontBakedLoadGlyph = rasterize;
  return l;
}();
} // namespace

void addSystemFonts(ImFontAtlas *atlas) {
  if (!atlas->Fonts.empty())
    throw std::invalid_argument("Add system fonts to an empty atlas");
  // One regular/bold pair per phase and ink polarity lets ImGui manage texture repacking,
  // invalidation and density changes for every glyph variant.
  for (int i = 0; i < phases * 4; ++i) {
    ImFontConfig cfg;
    cfg.SizePixels = 13;
    cfg.FontNo = i;
    cfg.FontLoader = &loader;
    std::snprintf(cfg.Name, sizeof(cfg.Name), "System %s %s %d", i & 1 ? "Bold" : "Regular",
                  i >= phases * 2 ? "light" : "dark", i / 2 % phases);
    if (!atlas->AddFont(&cfg))
      throw std::runtime_error("Core Text system font unavailable");
  }
}

// Opt into pair positions while retaining the cached glyph masks. Apply
// only to simple one-to-one runs. Ligatures need a glyph-index atlas.
static std::vector<CGPoint> positions(ImFont *font, float size, const char *text,
                                      float &startX, bool center) {
  std::vector<CGPoint> result;
  auto string = CFStringCreateWithCString(nullptr, text, kCFStringEncodingUTF8);
  if (!string)
    return result;
  auto f = face(font->Sources[0], size);
  auto attributes = CFAttributedStringCreateMutable(nullptr, 0);
  CFAttributedStringReplaceString(attributes, CFRangeMake(0, 0), string);
  CFIndex length = CFStringGetLength(string);
  CFAttributedStringSetAttribute(attributes, CFRangeMake(0, length), kCTFontAttributeName, f);
  auto line = CTLineCreateWithAttributedString(attributes);
  auto runs = CTLineGetGlyphRuns(line);
  if (CFArrayGetCount(runs) == 1 && CTLineGetGlyphCount(line) == length) {
    auto run = static_cast<CTRunRef>(CFArrayGetValueAtIndex(runs, 0));
    if (CTRunGetStatus(run) == kCTRunStatusNoStatus) {
      result.resize(length);
      CTRunGetPositions(run, CFRangeMake(0, 0), result.data());
      if (center)
        startX += .5f * (font->CalcTextSizeA(size, 1e6f, 0, text).x -
                         CTLineGetTypographicBounds(line, nullptr, nullptr, nullptr));
    }
  }
  CFRelease(line);
  CFRelease(attributes);
  CFRelease(f);
  CFRelease(string);
  return result;
}

bool drawSystemText(const Context &ui, ImFont *font, float size, float startX, ImU32 color,
                    const char *text, const ImVec4 &clip, bool kern, bool center) {
  if (font->Sources.empty() || font->Sources[0]->FontLoader != &loader)
    return false;
  const int weight = font->Sources[0]->FontNo & 1;
  auto &fonts = font->OwnerAtlas->Fonts;
  if (fonts.Size < phases * 4 || fonts[weight] != font)
    return false;
  auto *draw = ui.draw;
  // Disabled text can be pale gray but still darker than its backing.
  const int sum = ((color >> IM_COL32_R_SHIFT) & 255) + ((color >> IM_COL32_G_SHIFT) & 255) +
                  ((color >> IM_COL32_B_SHIFT) & 255);
  const bool lightInk = ui.disabled ? ui.theme.dark : sum > 3 * 128;
  const auto *baked = font->GetFontBaked(size);
  const float d = baked->RasterizerDensity;
  const float scale = size / baked->Size;
  const int count = phaseCount(baked->Size * d);
  auto flags = draw->Flags;
  draw->Flags |= ImDrawListFlags_TextNoPixelSnap;
  const auto pen = kern ? positions(font, size, text, startX, center) : std::vector<CGPoint>{};
  size_t glyph = 0;
  float x = startX, baseline = ui.baseline;
  while (*text) {
    unsigned cp;
    text += ImTextCharFromUtf8(&cp, text, nullptr);
    if (cp == '\n') {
      baseline += size;
      x = startX;
      continue;
    }
    if (cp == '\r')
      continue;
    if (glyph < pen.size())
      x = startX + pen[glyph++].x;
    // Keep exact advances, quantize only the origin of the mask. Use floor
    // for negative coordinates when a label scrolls past the left edge.
    const float pixel = std::floor(x * d);
    const int phase = int((x * d - pixel) * count);
    auto variant = fonts[(phase + (lightInk ? phases : 0)) * 2 + weight];
    variant->CurrentRasterizerDensity = d;
    const float y = baseline - variant->GetFontBaked(size)->Ascent * scale;
    variant->RenderChar(draw, size, {pixel / d, y}, color, cp, &clip);
    x += variant->GetFontBaked(size)->GetCharAdvance(cp) * scale;
  }
  draw->Flags = flags;
  return true;
}
} // namespace MacUI
