#include <macui/typography.hpp>
#include <macui/ui.hpp>
#include <CoreText/CoreText.h>
#include <cmath>
#include <cstdio>

#define CHECK(expr)                                                                            \
  do {                                                                                         \
    if (!(expr)) {                                                                             \
      std::fprintf(stderr, "Line %d: %s failed\n", __LINE__, #expr);                           \
      return 1;                                                                                \
    }                                                                                          \
  } while (false)

namespace {
double systemAdvance(bool bold, float size) {
  auto font = CTFontCreateUIFontForLanguage(
      bold ? kCTFontUIFontEmphasizedSystem : kCTFontUIFontSystem, size, nullptr);
  const UniChar text[] = {'C', 'o', 'n', 't', 'i', 'n', 'u', 'e'};
  CGGlyph glyphs[8];
  CTFontGetGlyphsForCharacters(font, text, glyphs, 8);
  double width =
      CTFontGetAdvancesForGlyphs(font, kCTFontOrientationHorizontal, glyphs, nullptr, 8);
  CFRelease(font);
  return width;
}

int run() {
  auto &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.DisplaySize = {640, 320};
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  MacUI::addSystemFonts(io.Fonts);
  MacUI::Context ui;
  double seconds = 0;
  for (float density : {1.f, 2.f, 1.f}) {
    io.DisplayFramebufferScale = {density, density};
    ImGui::NewFrame();
    ui.begin(seconds);
    for (int weight : {0, 1}) {
      auto font = io.Fonts->Fonts[weight];
      for (float size : {11.f, 13.f, 17.f, 26.f}) {
        ImGui::PushFont(font, size);
        CHECK(font->GetFontBaked(size)->RasterizerDensity == density);
        CHECK(std::abs(font->CalcTextSizeA(size, 1000, 0, "Continue").x -
                       systemAdvance(weight, size)) < .001);
        auto before = ui.draw->VtxBuffer.Size;
        auto flags = ui.draw->Flags;
        ui.text({30, 20, 200, 50}, "Continue", size, 0, true);
        CHECK(ui.draw->Flags == flags);
        CHECK(ui.draw->VtxBuffer.Size == before + 8 * 4);
        for (int i = before; i < ui.draw->VtxBuffer.Size; ++i) {
          auto pos = ui.draw->VtxBuffer[i].pos;
          CHECK(pos.x * density == std::round(pos.x * density));
          CHECK(pos.y * density == std::round(pos.y * density));
        }
        ImGui::PopFont();
      }
    }
    auto sample = [&](float x, MacUI::Color ink) {
      ui.text({x, 80, 60, 28}, "H", 13, ink);
      return ui.draw->VtxBuffer.back();
    };
    auto a = sample(20, MacUI::rgb(0));
    auto b = sample(20 + .6f / density, MacUI::rgb(0));
    auto c = sample(20, MacUI::rgb(0xffffff));
    // A new phase can expand the glyph box by one pixel. A whole-pixel
    // translation must reuse the same mask at exactly the new origin.
    auto shifted = sample(20 + 1 / density, MacUI::rgb(0));
    CHECK(shifted.pos.x == a.pos.x + 1 / density);
    CHECK(shifted.uv.x == a.uv.x && shifted.uv.y == a.uv.y);
    CHECK(a.uv.x != b.uv.x || a.uv.y != b.uv.y);
    CHECK(a.uv.x != c.uv.x || a.uv.y != c.uv.y);
    auto before = ui.draw->VtxBuffer.Size;
    ui.text({-2, 12, 9, 20}, "Café", 13);
    CHECK(ui.draw->VtxBuffer.Size > before);
    for (int i = before; i < ui.draw->VtxBuffer.Size; ++i)
      CHECK(ui.draw->VtxBuffer[i].pos.x <= 7);
    ui.end();
    ImGui::Render();
    seconds += 1. / 60;
  }
  return 0;
}
} // namespace

int main() {
  ImGui::CreateContext();
  int result = run();
  ImGui::DestroyContext();
  return result;
}
