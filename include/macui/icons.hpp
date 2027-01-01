#pragma once
#include "ui.hpp"
#include <span>
#include <string_view>

namespace MacUI {
enum class IconWeight { Light, Regular, Medium, Semibold, Bold };

struct BundledIcon {
  std::string_view name;
  unsigned code;
  std::string_view category, style, aliases, tags;
};
std::span<const BundledIcon> bundledIcons();
// Resolve a Forma Symbols name or alias. The optional "forma:" prefix is accepted.
const BundledIcon *bundledIcon(std::string_view name);

// For a separately constructed atlas call release() after renderer shutdown
// and before DestroyContext. The shared icons() atlas handles its own cleanup.
class IconAtlas {
public:
  IconAtlas() = default;
  IconAtlas(const IconAtlas &) = delete;
  IconAtlas &operator=(const IconAtlas &) = delete;
  bool draw(Context &, const std::string &name, Rect, Color maskInk = IM_COL32_WHITE,
            IconWeight weight = IconWeight::Regular);
  void release();

private:
  struct Slot {
    const BundledIcon *icon = nullptr;
    IconWeight weight = IconWeight::Regular;
    int frame = -1, pixels = 0;
    ImVec2 uv0{}, uv1{};
  };
  ImTextureData texture;
  std::vector<Slot> slots;
};
// Shared SDK atlas. Automatically released with the current ImGui context.
IconAtlas &icons();
} // namespace MacUI
