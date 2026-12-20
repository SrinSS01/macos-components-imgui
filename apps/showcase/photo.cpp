#include "app.hpp"
#include <filesystem>
#include <imgui_internal.h>
#include <png.h>
#include <stdexcept>

// The RGB source is a CC0 photograph, independent of both renderers.
// Backend shutdown retires the GPU allocation before releasePhoto().
namespace {
ImTextureData photo;
}
void releasePhoto() {
  if (!photo.RefCount)
    return;
  ImGui::UnregisterUserTexture(&photo);
  photo.DestroyPixels();
}
void photograph(ImDrawList *draw, ImVec2 min, ImVec2 max, bool fixture) {
  if (!photo.RefCount) {
    auto path = std::filesystem::path(MACUI_ROOT) / "reference/assets/coffee.png";
    png_image image{};
    image.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_file(&image, path.string().c_str()) || image.width != 600 ||
        image.height != 400) {
      png_image_free(&image);
      throw std::runtime_error("Missing or invalid photograph");
    }
    image.format = PNG_FORMAT_RGBA;
    photo.Create(ImTextureFormat_RGBA32, 600, 400);
    photo.UseColors = true;
    if (!png_image_finish_read(&image, nullptr, photo.GetPixels(), 0, nullptr)) {
      png_image_free(&image);
      throw std::runtime_error("PNG decode failed");
    }
    png_image_free(&image);
    ImGui::RegisterUserTexture(&photo);
  }
  // The paired fixture uses the source center at unit scale. Only the
  // interactive playground scales to cover the available bounds.
  float w = max.x - min.x, h = max.y - min.y;
  float scale = fixture ? 1.f : std::max(w / 600, h / 400);
  float x = w / (1200 * scale), y = h / (800 * scale);
  draw->AddImage(photo.GetTexRef(), min, max, {.5f - x, .5f - y}, {.5f + x, .5f + y});
}
