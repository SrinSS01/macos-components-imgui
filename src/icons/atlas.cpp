#include <macui/icons.hpp>
#include <imgui_internal.h> // ImGui 1.92 user texture registration and subregion updates
#include <algorithm>
#include <cmath>

namespace MacUI {
namespace {
constexpr int side = 2048, tile = 80, large = 216;
constexpr int columns = side / tile, smallCount = columns * ((side - large) / tile);
constexpr int total = smallCount + side / large;

} // namespace

void IconAtlas::release() {
  if (texture.RefCount) {
    ImGui::UnregisterUserTexture(&texture);
    texture.DestroyPixels();
  }
  slots.clear();
}
bool rasterForma(const BundledIcon &, IconWeight, int, unsigned char *, int);

IconAtlas &icons() {
  static auto cleanup = +[](ImGuiContext *, ImGuiContextHook *hook) {
    auto *atlas = static_cast<IconAtlas *>(hook->UserData);
    atlas->release();
    delete atlas;
  };
  auto *ctx = ImGui::GetCurrentContext();
  for (auto &hook : ctx->Hooks)
    if (hook.Callback == cleanup)
      return *static_cast<IconAtlas *>(hook.UserData);
  auto *atlas = new IconAtlas;
  ImGuiContextHook hook;
  hook.Type = ImGuiContextHookType_Shutdown;
  hook.Callback = cleanup;
  hook.UserData = atlas;
  ImGui::AddContextHook(ctx, &hook);
  return *atlas;
}

bool IconAtlas::draw(Context &u, const std::string &name, Rect box, Color ink,
                     IconWeight weight) {
  if (box.w <= 0 || box.h <= 0)
    return false;
  const auto *symbol = bundledIcon(name);
  if (!symbol)
    return false;
  if (!texture.RefCount) {
    texture.Create(ImTextureFormat_RGBA32, side, side);
    texture.UseColors = true;
    ImGui::RegisterUserTexture(&texture);
  }
  if (slots.empty())
    slots.resize(total);
  const int frame = ImGui::GetFrameCount();
  float extent = std::min(box.w, box.h);
  const int pixels =
      std::clamp(int(std::round(extent * ImGui::GetIO().DisplayFramebufferScale.x)), 8,
                 extent <= 48 ? tile - 2 : 208);
  const bool big = pixels > tile - 2;
  const int start = big ? smallCount : 0, end = big ? total : smallCount;
  int pick = start;
  for (int i = start; i < end; ++i) {
    if (slots[i].icon == symbol && slots[i].pixels == pixels && slots[i].weight == weight) {
      pick = i;
      break;
    }
    if (slots[i].frame < slots[pick].frame)
      pick = i;
  }
  auto &slot = slots[pick];
  if (slot.icon != symbol || slot.pixels != pixels || slot.weight != weight) {
    if (slot.frame == frame)
      return false;
    const int size = big ? large : tile;
    const int x = big ? (pick - start) * size : pick % columns * size;
    const int y = big ? side - large : pick / columns * size;
    auto *dst = static_cast<unsigned char *>(texture.GetPixelsAt(x, y));
    if (!rasterForma(*symbol, weight, pixels, dst, texture.GetPitch())) {
      slot = {};
      return false;
    }
    ImTextureDataQueueUpload(&texture, x, y, pixels, pixels);
    slot.icon = symbol;
    slot.weight = weight;
    slot.pixels = pixels;
    slot.uv0 = {float(x) / side, float(y) / side};
    slot.uv1 = {float(x + pixels) / side, float(y + pixels) / side};
  }
  slot.frame = frame;
  ImVec2 p{box.x + (box.w - extent) * .5f, box.y + (box.h - extent) * .5f};
  u.draw->AddImage(texture.GetTexRef(), p, {p.x + extent, p.y + extent}, slot.uv0, slot.uv1,
                   ink);
  return true;
}
} // namespace MacUI
