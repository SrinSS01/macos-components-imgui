#include <macui/geometry.hpp>
#include <macui/views.hpp>
#include <cmath>

namespace MacUI {
namespace {
// 25F84, regular alert and confirmationDialog. The line boxes include
// a 13 pt baseline offset. Keep measurement and rendering on the same face.
constexpr float typeSize = 13, leading = 16;
using Lines = std::vector<std::string>;

Lines wrap(ImFont *font, const std::string &text, float width) {
  Lines lines;
  const char *p = text.data(), *end = p + text.size();
  while (p < end) {
    const char *nl = std::find(p, end, '\n');
    if (p == nl)
      lines.emplace_back();
    while (p < nl) {
      const char *next = font->CalcWordWrapPosition(typeSize, p, nl, width);
      lines.emplace_back(p, next);
      p = next;
      while (p < nl && (*p == ' ' || *p == '\t'))
        ++p;
    }
    if (p < end)
      ++p;
  }
  return lines;
}

struct Layout {
  ImFont *heading;
  Lines title, message;
  float gap, textHeight;
  Rect panel, cancel, action;
  bool single;

  Layout(Rect host, Presentation mode, const std::string &name, const std::string &body,
         const std::string &confirm) {
    auto &fonts = ImGui::GetIO().Fonts->Fonts;
    heading = fonts.Size > 1 ? fonts[1] : ImGui::GetFont();
    const bool sheet = mode == Presentation::Sheet;
    const float width = std::min(sheet ? 460.f : 260.f, host.w);
    const float column = std::max(1.f, width - 44);
    title = wrap(heading, name, column);
    message = wrap(ImGui::GetFont(), body, column);
    gap = title.empty() || message.empty() ? 0 : 10;
    textHeight = leading * (title.size() + message.size()) + gap;
    single = mode == Presentation::Information;
    float half = (width - 40) / 2;
    auto fits = [&](const char *s) {
      return ImGui::GetFont()->CalcTextSizeA(typeSize, 1e6f, 0, s).x + 24 <= half;
    };
    bool stack = !single && (!fits(confirm.c_str()) || !fits("Cancel"));
    float height = std::min(host.h, 20 + textHeight + 16 + 28 + 16 + (stack ? 36 : 0));
    float top = sheet ? std::min(40.f, host.h - height) : (host.h - height) / 2;
    panel = {std::round(host.x + (host.w - width) * .5f), std::round(host.y + top), width, height};
    const float w = std::max(1.f, stack || single ? width - 32 : half);
    cancel = panel.relative({16, height - 44, w, 28});
    action = {panel.max().x - 16 - w, cancel.y - (stack ? 36 : 0), w, 28};
  }
};

Hit button(Context &u, Rect r, const char *id, const std::string &label, Color face,
           Color ink, bool trailing = false) {
  auto hit = u.hit(id, r, "button", label.c_str());
  auto paint = [&](Color c) { superellipse(u.draw, r, c, 14, 1.98); };
  paint(face);
  if (hit.down || hit.over)
    paint(rgb(hit.down ? 0 : 0xffffff, hit.down ? 35 : 14));
  // The trailing label has half a point of optical offset in the paired probe.
  if (trailing)
    r.x += .5f;
  u.text(r, label, typeSize, ink, true, 0, true);
  return hit;
}

int render(Context &u, Rect host, const Layout &layout, Presentation mode,
           const std::string &name, const std::string &body, const std::string &confirm,
           DialogAction role, bool popup) {
  const bool dark = u.theme.dark, danger = role == DialogAction::Destructive;
  const Rect r = layout.panel;
  // Apparent rim profiles fitted separately over the two system veils.
  const float corner = dark ? 35.668f : 40.976f;
  const double exponent = dark ? 2.94154 : 3.32357;
  if (mode != Presentation::Panel)
    u.fill(host, dark ? rgb(0x131414, 142) : rgb(0xb6b6b6, 158));
  if (u.glassCallback) {
    Glass g{r.x, r.y, r.w, r.h, corner};
    g.dialog = true;
    g.lens = 0;
    g.blur = 40;
    g.shadow = dark ? .50f : .22f;
    g.opaque = u.theme.contrast;
    u.glass(g);
  } else {
    superellipse(u.draw, r.inset(-1), rgb(0, dark ? 255 : 40), corner + 1, exponent);
    superellipse(u.draw, r, rgb(dark ? 0x646565 : 0xf0f0f0), corner, exponent);
    superellipse(u.draw, r.inset(1), rgb(dark ? 0x1a1a1a : 0xdcdcdc), corner - 1, exponent);
  }
  u.semantics.push_back({"dialog", name, body, r, popup, u.disabled});
  Color ink = u.theme.contrast ? rgb(dark ? 0xffffff : 0) : rgb(dark ? 0xe0e0e0 : 0x252525);
  const float top = r.y + 20;
  Rect viewport{r.x + 16, top, r.w - 22, layout.action.y - 16 - top};
  auto text = [&](float offset) {
    Rect line{r.x + 22, top - offset, r.w - 44, leading};
    auto block = [&](const Lines &lines) {
      for (const auto &s : lines) {
        if (line.max().y > viewport.y && line.y < viewport.max().y)
          u.text(line, s, typeSize, ink, false, 0, true);
        line.y += leading;
      }
    };
    ImGui::PushFont(layout.heading, typeSize);
    block(layout.title);
    ImGui::PopFont();
    line.y += layout.gap;
    block(layout.message);
  };
  if (layout.textHeight > viewport.h) {
    auto storage = ImGui::GetStateStorage();
    auto key = ImGui::GetID("message-scroll");
    ScrollState state;
    if (!ImGui::IsWindowAppearing()) {
      state.y = storage->GetFloat(key);
      state.velocity = storage->GetFloat(ImGui::GetID("velocity"));
    }
    scroll(u, "message", viewport, layout.textHeight, state, text);
    storage->SetFloat(key, state.y);
    storage->SetFloat(ImGui::GetID("velocity"), state.velocity);
  } else
    text(0);

  Hit cancel{};
  if (!layout.single)
    cancel = button(u, layout.cancel, "cancel", "Cancel",
                    dark ? rgb(0xffffff, 25) : rgb(0, 16), ink);
  Color face = u.theme.accent, label = rgb(0xffffff);
  if (danger) {
    face = dark ? rgb(0xff4141, 74) : rgb(0xff383c, 59);
    label = rgb(dark ? 0xf01e14 : 0xff383c);
  }
  auto action = button(u, layout.action, "confirm", confirm, face, label, !layout.single);
  if (cancel.clicked || (popup && ImGui::IsKeyPressed(ImGuiKey_Escape, false)))
    return -1;
  if (action.clicked ||
      (popup && !danger && !u.disabled && ImGui::IsKeyPressed(ImGuiKey_Enter, false)))
    return 1;
  return 0;
}
} // namespace

int dialogPreview(Context &u, const char *id, Rect host, Presentation mode,
                  const std::string &title, const std::string &message, const std::string &confirm,
                  DialogAction role) {
  if (host.w < 64 || host.h < 80)
    return 0;
  ImGui::PushID(id);
  ImGui::PushClipRect(host.min(), host.max(), true);
  Layout layout(host, mode, title, message, confirm);
  int response = render(u, host, layout, mode, title, message, confirm, role, false);
  ImGui::PopClipRect();
  ImGui::PopID();
  return response;
}

int dialog(Context &u, const char *id, bool &open, Presentation mode, const std::string &title,
           const std::string &message, const std::string &confirm, DialogAction role) {
  if (!open)
    return 0;
  if (!ImGui::IsPopupOpen(id))
    ImGui::OpenPopup(id);
  auto *view = ImGui::GetMainViewport();
  Rect host{view->Pos.x, view->Pos.y, view->Size.x, view->Size.y};
  Layout layout(host, mode, title, message, confirm);
  // Cover the dimmed host to keep outside clicks from reopening the popup.
  Rect window = mode == Presentation::Panel ? layout.panel : host;
  ImGui::SetNextWindowPos(window.min());
  ImGui::SetNextWindowSize({window.w, window.h});
  int response = 0;
  if (ImGui::BeginPopup(id, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground |
                                ImGuiWindowFlags_NoMove)) {
    auto old = u.draw;
    u.draw = ImGui::GetWindowDrawList();
    u.draw->PushClipRectFullScreen();
    response = render(u, host, layout, mode, title, message, confirm, role, true);
    if (response) {
      open = false;
      ImGui::CloseCurrentPopup();
    }
    u.draw->PopClipRect();
    u.draw = old;
    ImGui::EndPopup();
  }
  return response;
}
} // namespace MacUI
