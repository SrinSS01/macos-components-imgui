#include <macui/typography.hpp>
#include <macui/ui.hpp>
#include <cmath>
#include <imgui.h>
#include <misc/freetype/imgui_freetype.h>
#include <cstdio>
#include <initializer_list>
#include <stdexcept>

#define CHECK(expr)                                                                            \
  do {                                                                                         \
    if (!(expr)) {                                                                             \
      std::fprintf(stderr, "Line %d: %s failed\n", __LINE__, #expr);                           \
      return 1;                                                                                \
    }                                                                                          \
  } while (false)

static int exercise(void (*load)(ImFontAtlas *)) {
  auto &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.DisplaySize = {320, 180};
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  load(io.Fonts);
  CHECK(io.Fonts->Fonts.Size == 2);
  auto *regular = io.Fonts->Fonts[0];
  auto *bold = io.Fonts->Fonts[1];
  CHECK(regular->Sources[0]->FontData != bold->Sources[0]->FontData);
  CHECK(!(bold->Sources[0]->FontLoaderFlags & ImGuiFreeTypeLoaderFlags_Bold));
  try {
    load(io.Fonts);
    CHECK(false);
  } catch (const std::invalid_argument &) {
    CHECK(io.Fonts->Fonts.Size == 2);
  }

  MacUI::Context ui;
  for (float scale : {1.f, 1.25f, 1.5f, 2.f}) {
    io.DisplayFramebufferScale = {scale, scale};
    ImGui::NewFrame();
    ui.begin(ImGui::GetTime());
    for (auto *font : {regular, bold}) {
      ImGui::PushFont(font, 13);
      auto *baked = font->GetFontBaked(13);
      CHECK(baked->RasterizerDensity == scale);
      // Include the command symbol, checkmark and disclosure marks used in menus.
      for (auto cp : {0x41, 0x2318, 0x2713, 0x2039, 0x203a}) {
        auto *glyph = baked->FindGlyphNoFallback(cp);
        CHECK(glyph && glyph->Visible && glyph->AdvanceX > 0);
      }
      // Every unclipped mask should sample 1:1 even for a centered label
      // with a fractional left edge. Keep the measured run width fractional.
      const int first = ui.draw->VtxBuffer.Size;
      ui.text({7.25f, 12.5f, 290, 42}, "Continue", 13, 0, true);
      CHECK(ui.draw->VtxBuffer.Size - first == 8 * 4);
      for (int i = first; i < ui.draw->VtxBuffer.Size; ++i) {
        auto point = ui.draw->VtxBuffer[i].pos;
        for (float pixel : {point.x * scale, point.y * scale})
          CHECK(std::abs(pixel - std::round(pixel)) < .001f);
      }
      if (scale == 1 && font == regular)
        CHECK(std::abs(regular->CalcTextSizeA(13, 1000, 0, "Continue").x - 55.3438f) < .1f);
      ImGui::PopFont();
    }
    CHECK(regular->CalcTextSizeA(13, 1000, 0, "Continue").x !=
          bold->CalcTextSizeA(13, 1000, 0, "Continue").x);
    ui.end();
    ImGui::Render();
  }
  return 0;
}

int main() {
  ImGui::CreateContext();
  int result = exercise(MacUI::addEmbeddedFonts);
  ImGui::DestroyContext();
#ifndef MACUI_CORETEXT
  // The same static bytes must be reusable in a fresh atlas after teardown.
  ImGui::CreateContext();
  result |= exercise(MacUI::addDefaultFonts);
  ImGui::DestroyContext();
#endif
  return result;
}
