#pragma once
#include <filesystem>

namespace WebImages {
// Decode an RGB or RGBA PNG into the caller's fixed-size pixel buffer.
bool read(const std::filesystem::path &, int width, int height, int channels,
          void *pixels);
} // namespace WebImages
