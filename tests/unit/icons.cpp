#include <macui/icons.hpp>
#include <imgui_internal.h>
#include <cstdio>
using namespace MacUI;
#define CHECK(c)                                                                               \
  do {                                                                                         \
    if (!(c)) {                                                                                \
      std::fprintf(stderr, "line %d: %s\n", __LINE__, #c);                                     \
      return 1;                                                                                \
    }                                                                                          \
  } while (false)
int main() {
  ImGui::CreateContext();
  auto &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.DisplaySize = {800, 600};
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  io.Fonts->AddFontDefault();
  IconAtlas atlas;
  Context u;
  ImGui::NewFrame();
  u.begin(0);
  Rect r{100, 100, 100, 100};
  CHECK(!atlas.draw(u, "absent", r));
  CHECK(atlas.draw(u, "heart", {100, 100, 64, 32}, rgb(0x007aff)));
  const auto &v = u.draw->VtxBuffer;
  CHECK(v.back().col == rgb(0x007aff));
  CHECK(v[v.Size - 4].pos.x == 116 && v[v.Size - 4].pos.y == 100);
  CHECK(ImGui::GetCurrentContext()->UserTextures.Size == 1);
  u.end();
  ImGui::Render();
  atlas.release();
  CHECK(ImGui::GetCurrentContext()->UserTextures.empty());
  CHECK(bundledIcons().size() == 8533);
  CHECK(bundledIcon("share") == bundledIcon("square.and.arrow.up"));
  CHECK(bundledIcon("square.grid.2x2") == bundledIcon("rectangle.grid.2x2"));
  CHECK(!bundledIcon("invalid.name"));
  // Distinct atlas slots and increasing coverage for the same symbol.
  ImGui::NewFrame();
  u.begin(0);
  unsigned previous = 0;
  for (int w = 0; w < 5; w++) {
    CHECK(icons().draw(u, "minus", {0, 0, 36, 36}, rgb(0), IconWeight(w)));
    auto uv = u.draw->VtxBuffer[u.draw->VtxBuffer.Size - 4].uv;
    auto *texture = ImGui::GetCurrentContext()->UserTextures.front();
    unsigned alpha = 0;
    for (int y = 0; y < 36; y++)
      for (int x = 0; x < 36; x++)
        alpha += static_cast<unsigned char *>(texture->GetPixelsAt(
            int(uv.x * texture->Width) + x, int(uv.y * texture->Height) + y))[3];
    CHECK(alpha > previous);
    previous = alpha;
  }
  u.end();
  ImGui::Render();
  int aliasCount = 0;
  for (auto &symbol : bundledIcons()) {
    std::string id = "forma:" + std::string(symbol.name);
    CHECK(bundledIcon(id) == &symbol);
    auto aliases = symbol.aliases;
    while (!aliases.empty()) {
      auto cut = aliases.find('|');
      CHECK(bundledIcon(aliases.substr(0, cut)) == &symbol);
      ++aliasCount;
      if (cut == aliases.npos)
        break;
      aliases.remove_prefix(cut + 1);
    }
    ImGui::NewFrame();
    u.begin(ImGui::GetTime());
    for (int w = 0; w < 5; ++w)
      for (float size : {18.f, 36.f, 104.f}) {
        if (!icons().draw(u, id, {0, 0, size, size}, rgb(0), IconWeight(w))) {
          std::fprintf(stderr, "Missing pixels for %s weight %d at %.0f\n", id.c_str(), w,
                       size);
          return 1;
        }
      }
    u.end();
    ImGui::Render();
  }
  CHECK(aliasCount == 208);
  ImGui::DestroyContext();
}
