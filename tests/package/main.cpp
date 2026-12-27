#include <macui/selection.hpp>
#include <macui/typography.hpp>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_vulkan.h>

int main() {
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  auto &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.DisplaySize = {640, 480};
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  MacUI::addEmbeddedFonts(io.Fonts);
  ImGui::NewFrame();
  MacUI::Context ui;
  float volume = .5f;
  ImGui::SetNextWindowSize({320, 160});
  ImGui::Begin("Audio");
  ui.beginInWindow();
  MacUI::slider(ui, "Volume", volume);
  ui.end();
  ImGui::End();
  ImGui::Render();
  const bool drew = ImGui::GetDrawData()->TotalVtxCount > 0;
  ImGui::DestroyContext();
  return drew ? 0 : 1;
}
