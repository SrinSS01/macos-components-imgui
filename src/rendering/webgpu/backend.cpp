#include <macui/webgpu.hpp>
#include "software.hpp"
#include <emscripten/em_js.h>

namespace MacUI::WebGPU {
namespace {
// The browser copies each view synchronously during queue.writeBuffer/Texture.
// Do not hold a view into the growable WASM heap across calls.
EM_JS(void, beginFrame, (int w, int h, float sx, float sy, int vb, int ib), {
  Module.macuiRenderer.begin(w, h, sx, sy, vb, ib);
});
EM_JS(void, upload, (int id, int w, int h, int x, int y, int dx, int dy, const void *p), {
  Module.macuiRenderer.texture(id, w, h, x, y, dx, dy, HEAPU8, p);
});
EM_JS(void, release, (int id), { Module.macuiRenderer.release(id); });
EM_JS(void, mesh, (int v, const void *vp, int vn, int i, const void *ip, int inBytes), {
  Module.macuiRenderer.mesh(HEAPU8, v, vp, vn, i, ip, inBytes);
});
EM_JS(void, draw, (int id, int x, int y, int w, int h, int count, int first, int base), {
  Module.macuiRenderer.draw(id, x, y, w, h, count, first, base);
});
EM_JS(void, composite, (int x, int y, int w, int h, const float *uniforms), {
  Module.macuiRenderer.glass(x, y, w, h, HEAPF32.subarray(uniforms >> 2, (uniforms >> 2) + 32));
});
EM_JS(void, endFrame, (), { Module.macuiRenderer.end(); });

EM_JS(int, useCPU, (), { return Module.macuiRenderer.software ? 1 : 0; });
bool software;

void update(ImTextureData &texture) {
  if (texture.Status == ImTextureStatus_WantDestroy && texture.UnusedFrames > 0) {
    if (!software)
      release(int(texture.TexID));
    texture.SetTexID(ImTextureID_Invalid);
    texture.SetStatus(ImTextureStatus_Destroyed);
    return;
  }
  const bool create = texture.Status == ImTextureStatus_WantCreate;
  if (!create && texture.Status != ImTextureStatus_WantUpdates)
    return;
  if (texture.Format != ImTextureFormat_RGBA32)
    throw std::invalid_argument("Browser renderer requires RGBA32 textures");
  static unsigned nextTexture = 1;
  if (create)
    texture.SetTexID(nextTexture++);
  const auto &rect = texture.UpdateRect;
  const int x = create ? 0 : rect.x, y = create ? 0 : rect.y;
  if (!software)
    upload(int(texture.TexID), texture.Width, texture.Height, x, y,
           create ? texture.Width : rect.w, create ? texture.Height : rect.h,
           texture.GetPixelsAt(x, y));
  texture.SetStatus(ImTextureStatus_OK);
}

int width, height;
} // namespace

void init() {
  auto &io = ImGui::GetIO();
  software = useCPU();
  io.BackendRendererName = software ? "macui_software" : "macui_browser";
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures | ImGuiBackendFlags_RendererHasVtxOffset;
  io.Fonts->TexDesiredFormat = ImTextureFormat_RGBA32;
  // A material draw always resumes with the mesh pipeline already bound.
  ImGui::GetPlatformIO().DrawCallback_ResetRenderState = [](const ImDrawList *, const ImDrawCmd *) {};
}

void glass(const ImDrawList *, const ImDrawCmd *cmd) {
  uint32_t levels = 1;
  while (levels < 6 && (std::max(width, height) >> levels))
    ++levels;
  const auto &g = *static_cast<const Glass *>(cmd->UserCallbackData);
  const auto pass = detail::prepareMaterial(g, width, height, levels);
  if (!pass.width)
    return;
  if (software)
    Software::glass(pass);
  else
    composite(pass.x, pass.y, pass.width, pass.height, pass.uniform[0]);
}

void render(ImDrawData &data) {
  static_assert(sizeof(ImDrawVert) == 20 && sizeof(ImDrawIdx) == 2);
  auto scale = data.FramebufferScale;
  width = int(std::round(data.DisplaySize.x * scale.x));
  height = int(std::round(data.DisplaySize.y * scale.y));
  if (width <= 0 || height <= 0)
    return;
  if (data.Textures)
    for (auto *texture : *data.Textures)
      update(*texture);
  if (software)
    Software::begin(width, height, scale);
  else
    beginFrame(width, height, data.DisplaySize.x, data.DisplaySize.y,
               data.TotalVtxCount * sizeof(ImDrawVert),
               (data.TotalIdxCount + data.CmdListsCount) * sizeof(ImDrawIdx));
  int vertex = 0, index = 0;
  for (auto *list : data.CmdLists) {
    if (!software)
      mesh(vertex * 20, list->VtxBuffer.Data, list->VtxBuffer.Size * 20,
           index * 2, list->IdxBuffer.Data, list->IdxBuffer.Size * 2);
    for (const auto &cmd : list->CmdBuffer) {
      if (cmd.UserCallback) {
        cmd.UserCallback(list, &cmd);
        continue;
      }
      const auto r = cmd.ClipRect;
      const int x = std::max(0, int(r.x * scale.x)), y = std::max(0, int(r.y * scale.y));
      const int right = std::min(width, int(r.z * scale.x));
      const int bottom = std::min(height, int(r.w * scale.y));
      if (right <= x || bottom <= y || !cmd.ElemCount)
        continue;
      if (software)
        Software::draw(*list, cmd, x, y, right, bottom);
      else
        draw(int(cmd.GetTexID()), x, y, right - x, bottom - y, cmd.ElemCount,
             index + cmd.IdxOffset, vertex + cmd.VtxOffset);
    }
    vertex += list->VtxBuffer.Size;
    index += (list->IdxBuffer.Size + 1) & ~1; // WebGPU buffer writes are word-aligned.
  }
  if (software)
    Software::end();
  else
    endFrame();
}
} // namespace MacUI::WebGPU
