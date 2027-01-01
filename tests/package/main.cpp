#include <macui/icons.hpp>
#include <macui/selection.hpp>
#include <macui/typography.hpp>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_vulkan.h>

int main() {
  const auto *last = MacUI::bundledIcon("zzz");
  if (MacUI::bundledIcons().size() != 8533 || !last || last->code != 0xf0854)
    return 1;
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
  const bool icon = MacUI::icons().draw(ui, "speaker.wave.2.fill", ui.next(22, 22),
                                        ui.theme.ink(), MacUI::IconWeight::Medium);
  const bool sleep =
      MacUI::icons().draw(ui, "zzz", ui.next(22, 22), ui.theme.ink(), MacUI::IconWeight::Bold);
  MacUI::slider(ui, "Volume", volume);
  ui.end();
  ImGui::End();
  ImGui::Render();
  const bool drew = ImGui::GetDrawData()->TotalVtxCount > 0;
  ImGui::DestroyContext();
  return icon && sleep && drew ? 0 : 1;
}
