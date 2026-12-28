#pragma once
#include <macui/window.hpp>

namespace MacUI::detail {
WindowAction traffic(Context &, ImVec2 first, bool zoomed, float opacity = 1,
                     bool allowZoom = true, bool interactive = true);
}
