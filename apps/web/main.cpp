#include "app.hpp"
#include <macui/typography.hpp>
#include <macui/webgpu.hpp>
#include <emscripten/emscripten.h>

void initInput();
void updateInput();

namespace {
App app;
}

void submitGlass(const ImDrawList *list, const ImDrawCmd *cmd) {
  MacUI::WebGPU::glass(list, cmd);
}

EM_JS(void, configure, (), {
  const set = (value, fn) => {
    const ptr = stringToNewUTF8(value);
    fn(ptr);
    _free(ptr);
  };
  const params = new URLSearchParams(location.search);
  set(params.get('page') || "", _macuiPage);
  set(Module.macuiRenderer.api, _macuiAPI);
  set(Module.macuiRenderer.deviceName, _macuiDevice);
  if (params.get('appearance') === 'dark') _macuiDark();
});
EM_JS_DEPS(configure, "$stringToNewUTF8");

EM_JS(void, setPageTitle, (const char *page), {
  document.title = UTF8ToString(page) + " · MacUI";
});

extern "C" {
EMSCRIPTEN_KEEPALIVE void macuiPage(const char *page) { app.page = page; }
EMSCRIPTEN_KEEPALIVE void macuiAPI(const char *api) { app.graphicsAPI = api; }
EMSCRIPTEN_KEEPALIVE void macuiDevice(const char *name) { app.device = name; }
EMSCRIPTEN_KEEPALIVE void macuiDark() { app.appearance = "dark"; }

EMSCRIPTEN_KEEPALIVE void macuiFrame(float w, float h, float scale, float delta, double gpuMs) {
  auto &io = ImGui::GetIO();
  io.DisplaySize = {w, h};
  io.DisplayFramebufferScale = {scale, scale};
  io.DeltaTime = delta;
  app.gpu = gpuMs;
  ++app.frame;
  updateInput();
  ImGui::NewFrame();
  app.draw();
  static std::string title;
  if (title != app.page) {
    title = app.page;
    setPageTitle(title.c_str());
  }
  ImGui::Render();
  MacUI::WebGPU::render(*ImGui::GetDrawData());
}
}

int main() {
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  auto &io = ImGui::GetIO();
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  io.IniFilename = nullptr;
  MacUI::WebGPU::init();
  MacUI::addEmbeddedFonts(io.Fonts);
  initInput();
  configure();
  return 0;
}
