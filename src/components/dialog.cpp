#include "dialog_motion.hpp"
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
  // The foreground fade has no popup window. Store the message position
  // in the caller so long, scrolled text stays put through dismissal.
  ImGuiStorage *owner = ImGui::GetStateStorage();
  ImGuiID offsetKey, velocityKey;

  Layout(const char *id, Rect host, Presentation mode, const std::string &name, const std::string &body,
         const std::string &confirm) {
    ImGui::PushID(id);
    offsetKey = ImGui::GetID("message-scroll");
    velocityKey = ImGui::GetID("message-velocity");
    ImGui::PopID();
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

using detail::DialogPose;

// Keep the clock on the owning ImGui window. The popup window can disappear
// on the response frame while the host continues painting its outgoing pose.
struct Transition {
  ImGuiStorage *storage = ImGui::GetStateStorage();
  ImGuiID seen, direction, age, scale, alpha, veil;
  float firstStep;

  Transition(const Context &u, const char *id) {
    ImGui::PushID(id);
    seen = ImGui::GetID("frame");
    direction = ImGui::GetID("visible");
    age = ImGui::GetID("age");
    scale = ImGui::GetID("initial-scale");
    alpha = ImGui::GetID("initial-alpha");
    veil = ImGui::GetID("initial-veil");
    ImGui::PopID();
    // Submit the first moving sample on the trigger frame. A stale interval
    // after a pause must not consume the bounce. Subsequent steps use real time.
    firstStep = u.theme.reduceMotion ? 1.f : std::min(float(u.delta), 1.f / 30);
  }

  DialogPose start(bool visible, DialogPose origin) const {
    storage->SetBool(direction, visible);
    storage->SetFloat(scale, origin.scale);
    storage->SetFloat(alpha, origin.opacity);
    storage->SetFloat(veil, origin.veil);
    storage->SetFloat(age, firstStep);
    return detail::dialogPose(visible, firstStep, origin);
  }

  DialogPose update(const Context &u, const char *id, bool visible) const {
    int frame = ImGui::GetFrameCount(), last = storage->GetInt(seen, -2);
    const bool fresh = last < frame - 1;
    if (!visible && fresh)
      return {};
    storage->SetInt(seen, frame);
    const bool opening = !fresh && storage->GetBool(direction);
    float elapsed = storage->GetFloat(age);
    DialogPose origin{storage->GetFloat(scale, .9f), storage->GetFloat(alpha),
                      storage->GetFloat(veil)};
    if (opening != visible || u.theme.reduceMotion) {
      // On reversal start from the last submitted pose, without advancing
      // both directions by the same frame interval.
      origin = fresh ? DialogPose{} : detail::dialogPose(opening, elapsed, origin);
      if (visible && !opening && origin.opacity == 0) {
        ImGui::PushID(id);
        storage->SetFloat(ImGui::GetID("message-scroll"), 0);
        storage->SetFloat(ImGui::GetID("message-velocity"), 0);
        ImGui::PopID();
      }
      return start(visible, origin);
    }
    if (last != frame)
      elapsed += float(u.delta);
    storage->SetFloat(age, elapsed);
    return detail::dialogPose(visible, elapsed, origin);
  }
};

struct Transform {
  ImVec2 center;
  float scale;

  Rect operator()(Rect r) const {
    if (scale == 1)
      return r;
    return {center.x + (r.x - center.x) * scale, center.y + (r.y - center.y) * scale,
            r.w * scale, r.h * scale};
  }

  // Scale the existing glyph quads about the same pivot as the glass. This
  // avoids changing line breaks or baking a font atlas at each transient size.
  void text(Context &u, Rect r, const std::string &s, Color ink, bool centered = false) const {
    auto &vertices = u.draw->VtxBuffer;
    const int start = vertices.Size;
    u.text(r, s, typeSize, ink, centered, 0, true);
    if (scale != 1)
      for (int i = start; i < vertices.Size; ++i) {
        auto &p = vertices[i].pos;
        p.x = center.x + (p.x - center.x) * scale;
        p.y = center.y + (p.y - center.y) * scale;
      }
  }
};

void button(Context &u, const Transform &transform, Hit hit, Rect r,
           const std::string &label, Color face, Color ink, bool trailing = false) {
  Rect bounds = transform(r);
  auto paint = [&](Color c) { superellipse(u.draw, bounds, c, 14 * transform.scale, 1.98); };
  paint(face);
  if (hit.down || hit.over)
    paint(rgb(hit.down ? 0 : 0xffffff, hit.down ? 35 : 14));
  if (trailing)
    r.x += .5f;
  transform.text(u, r, label, ink, true);
}

int render(Context &u, Rect host, const Layout &layout, const Transition &motion, Presentation mode,
           const std::string &name, const std::string &body, const std::string &confirm,
           DialogAction role, bool popup, DialogPose pose, bool interactive) {
  const bool dark = u.theme.dark, danger = role == DialogAction::Destructive;
  const Rect r = layout.panel;
  Transform transform{{r.x + r.w * .5f, r.y + r.h * .5f}, pose.scale};
  Hit cancel{}, action{};
  int response = 0;
  if (interactive) {
    // Resolve both keyboard and pointer actions before emitting any pixels,
    // so the veil, shadow, glass and text all start fading on this frame.
    u.semantics.push_back({"dialog", name, body, transform(r), popup, u.disabled});
    if (!layout.single)
      cancel = u.hit("cancel", transform(layout.cancel), "button", "Cancel");
    action = u.hit("confirm", transform(layout.action), "button", confirm.c_str());
    if (cancel.clicked || (popup && ImGui::IsKeyPressed(ImGuiKey_Escape, false)))
      response = -1;
    else if (action.clicked ||
             (popup && !danger && !u.disabled && ImGui::IsKeyPressed(ImGuiKey_Enter, false)))
      response = 1;
    if (response) {
      pose = motion.start(false, pose);
      if (pose.opacity == 0)
        return response;
      transform.scale = pose.scale;
      interactive = false;
    }
  }
  const Rect surface = transform(r);
  // Apparent rim profiles fitted separately over the two system veils.
  const float corner = (dark ? 35.668f : 40.976f) * pose.scale;
  const double exponent = dark ? 2.94154 : 3.32357;
  if (mode != Presentation::Panel)
    u.fill(host, rgb(dark ? 0x131414 : 0xb6b6b6, std::lround((dark ? 142 : 158) * pose.veil)));
  const int firstVertex = u.draw->VtxBuffer.Size;
  Glass g{surface.x, surface.y, surface.w, surface.h, corner};
  g.dialog = true;
  if (u.glassCallback) {
    g.scale = pose.scale;
    g.lens = 0;
    g.blur = 40;
    g.shadow = dark ? .50f : .22f;
    g.opaque = u.theme.contrast;
    u.glass(g);
  } else {
    u.glassBarrier(g);
    superellipse(u.draw, surface.inset(-1), rgb(0, dark ? 255 : 40), corner + 1, exponent);
    superellipse(u.draw, surface, rgb(dark ? 0x646565 : 0xf0f0f0), corner, exponent);
    superellipse(u.draw, surface.inset(1), rgb(dark ? 0x1a1a1a : 0xdcdcdc), corner - 1, exponent);
  }
  u.onGlass(cancel.id);
  u.onGlass(action.id);
  Color ink = u.theme.contrast ? rgb(dark ? 0xffffff : 0) : rgb(dark ? 0xe0e0e0 : 0x252525);
  const float top = r.y + 20;
  Rect viewport{r.x + 16, top, r.w - 22, layout.action.y - 16 - top};
  auto text = [&](float offset) {
    Rect line{r.x + 22, top - offset, r.w - 44, leading};
    auto block = [&](const Lines &lines) {
      for (const auto &s : lines) {
        if (line.max().y > viewport.y && line.y < viewport.max().y)
          transform.text(u, line, s, ink);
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
    auto storage = layout.owner;
    ScrollState state{storage->GetFloat(layout.offsetKey) * pose.scale,
                      storage->GetFloat(layout.velocityKey)};
    auto clip = transform(viewport);
    if (interactive)
      scroll(u, "message", clip, layout.textHeight * pose.scale, state,
             [&](float offset) { text(offset / pose.scale); });
    else {
      u.draw->PushClipRect(clip.min(), clip.max(), true);
      text(state.y / pose.scale);
      u.draw->PopClipRect();
    }
    storage->SetFloat(layout.offsetKey, state.y / pose.scale);
    storage->SetFloat(layout.velocityKey, interactive ? state.velocity : 0);
  } else
    text(0);

  if (!layout.single)
    button(u, transform, cancel, layout.cancel, "Cancel",
           dark ? rgb(0xffffff, 25) : rgb(0, 16), ink);
  Color face = u.theme.accent, label = rgb(0xffffff);
  if (danger) {
    face = dark ? rgb(0xff4141, 74) : rgb(0xff383c, 59);
    label = rgb(dark ? 0xf01e14 : 0xff383c);
  }
  button(u, transform, action, layout.action, confirm, face, label, !layout.single);
  if (pose.opacity < 1) {
    if (u.glassCallback) {
      g.dialogFade = 1 - pose.opacity;
      u.glass(g);
    } else {
      // The vector-only fallback has no captured backdrop.
      for (int i = firstVertex; i < u.draw->VtxBuffer.Size; ++i) {
        auto &c = u.draw->VtxBuffer[i].col;
        auto a = Color(std::lround((c >> IM_COL32_A_SHIFT) * pose.opacity));
        c = (c & ~IM_COL32_A_MASK) | (a << IM_COL32_A_SHIFT);
      }
    }
  }
  return response;
}
} // namespace

int dialogPreview(Context &u, const char *id, Rect host, Presentation mode,
                  const std::string &title, const std::string &message, const std::string &confirm,
                  DialogAction role, bool visible) {
  if (host.w < 64 || host.h < 80)
    return 0;
  const Transition motion(u, id);
  const auto pose = motion.update(u, id, visible);
  if (pose.opacity == 0)
    return 0;
  Layout layout(id, host, mode, title, message, confirm);
  ImGui::PushID(id);
  ImGui::PushClipRect(host.min(), host.max(), true);
  int response = render(u, host, layout, motion, mode, title, message, confirm, role, false, pose, visible);
  ImGui::PopClipRect();
  ImGui::PopID();
  return response;
}

int dialog(Context &u, const char *id, bool &open, Presentation mode, const std::string &title,
           const std::string &message, const std::string &confirm, DialogAction role) {
  const Transition motion(u, id);
  const auto pose = motion.update(u, id, open);
  const bool wasOpen = ImGui::IsPopupOpen(id);
  if (!open && !wasOpen && pose.opacity == 0)
    return 0;
  auto *view = ImGui::GetMainViewport();
  Rect host{view->Pos.x, view->Pos.y, view->Size.x, view->Size.y};
  Layout layout(id, host, mode, title, message, confirm);
  auto old = u.draw;
  if (!open) {
    // Programmatic close releases ImGui focus just like a button response.
    if (wasOpen && ImGui::BeginPopup(id, ImGuiWindowFlags_NoBackground |
                                            ImGuiWindowFlags_NoDecoration)) {
      ImGui::CloseCurrentPopup();
      ImGui::EndPopup();
    }
    if (pose.opacity > 0) {
      u.draw = ImGui::GetForegroundDrawList();
      render(u, host, layout, motion, mode, title, message, confirm, role, true, pose, false);
      u.draw = old;
    }
    return 0;
  }
  if (!wasOpen)
    ImGui::OpenPopup(id);
  Rect window = mode == Presentation::Panel ? layout.panel : host;
  ImGui::SetNextWindowPos(window.min());
  ImGui::SetNextWindowSize({window.w, window.h});
  int response = 0;
  if (ImGui::BeginPopup(id, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground |
                                ImGuiWindowFlags_NoMove)) {
    // Dear ImGui hides the popup's own list on its first sizing frame.
    // Paint the first sample on the foreground list so it reaches the screen.
    u.draw = !wasOpen ? ImGui::GetForegroundDrawList() : ImGui::GetWindowDrawList();
    u.draw->PushClipRectFullScreen();
    if (pose.opacity > 0)
      response = render(u, host, layout, motion, mode, title, message, confirm, role, true, pose, true);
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
