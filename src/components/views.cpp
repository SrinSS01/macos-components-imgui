#include "popup.hpp"
#include <macui/geometry.hpp>
#include <macui/views.hpp>
#include <algorithm>
namespace MacUI {
static Color paper(Context &ui) { return rgb(ui.theme.dark ? 0x28282a : 0xffffff); }
void separator(Context &u, Rect r) {
  u.fill(r, rgb(u.theme.dark ? 0xffffff : 0, u.theme.contrast ? 90 : 26));
}
void group(Context &u, Rect r) {
  u.fill(r, paper(u), 12);
  u.outline(r, rgb(u.theme.dark ? 0xffffff : 0, u.theme.contrast ? 120 : 23), 12);
}
void groupBox(Context &u, Rect r, const std::string &title) {
  u.fill({r.x, r.y + 12, r.w, r.h - 12}, rgb(u.theme.dark ? 0x292929 : 0xe7e7e7), 12);
  u.text({r.x + 11, r.y, r.w - 22, 14}, title, 11);
}
void badge(Context &u, Rect r, const std::string &title) {
  u.fill(r, u.theme.accent, r.h / 2);
  u.text(r, title, 11, rgb(0xffffff), true);
}
void notice(Context &u, Rect r, const std::string &title, const std::string &body) {
  u.glass({r.x, r.y, r.w, r.h, 17});
  u.text({r.x + 16, r.y + 9, r.w - 32, 19}, title, 14);
  u.text({r.x + 16, r.y + 30, r.w - 32, 20}, body, 12, u.theme.muted());
}
void tooltip(Context &u, Rect target, const std::string &label) {
  if (!ImGui::IsWindowHovered() || !ImGui::IsMouseHoveringRect(target.min(), target.max()))
    return;
  float width = ImGui::GetFont()->CalcTextSizeA(13, 1e4, 0, label.c_str()).x + 22;
  Rect r = detail::dropdown(detail::popupArea(), target, {width, 24}, 6);
  auto prev = u.draw;
  u.draw = ImGui::GetForegroundDrawList();
  u.fill(r, paper(u), 6);
  u.outline(r, u.theme.face(), 6);
  u.text(r, label, 12, 0, true);
  u.draw = prev;
}
bool disclosure(Context &u, const char *id, Rect r, bool &open) {
  auto h = u.hit(id, r, "disclosure");
  if (h.clicked)
    open = !open;
  float a = u.animate(h.id, open) * 1.5707963f;
  float x = r.x + r.w / 2, y = r.y + r.h / 2;
  auto p = [&](float dx, float dy) {
    return ImVec2{x + dx * std::cos(a) - dy * std::sin(a),
                  y + dx * std::sin(a) + dy * std::cos(a)};
  };
  for (int s : {-1, 1})
    u.draw->AddLine(p(-2, s * 4), p(2, 0), u.theme.muted(), 1.8f);
  return h.clicked;
}
bool divider(Context &u, const char *id, Rect r, float &width, float min, float max) {
  auto h = u.hit(id, r, "splitter");
  if (h.down || h.over)
    ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
  auto old = width;
  if (h.down)
    width += ImGui::GetIO().MouseDelta.x;
  if (h.focus)
    width +=
        (ImGui::IsKeyPressed(ImGuiKey_RightArrow) - ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) *
        5;
  width = std::clamp(width, min, max);
  separator(u, {r.x + r.w / 2, r.y, 1, r.h});
  return old != width;
}
static void drawScrollEdge(Context &u, Rect r, const ScrollHeader &header, float height,
                           float overflow, bool soft, const std::function<void(Rect)> &draw,
                           bool bottom) {
  const bool fixed = bottom || header.mode != HeaderMode::ScrollWithContent;
  const float y = bottom ? r.max().y - height : fixed ? r.y : r.y - overflow;
  Rect bar{r.x, y, r.w, height};
  if (height <= 0 || bar.max().y <= r.y)
    return;
  const Color background = header.background ? header.background | IM_COL32_A_MASK
                                             : rgb(u.theme.dark ? 0x1e1e1e : 0xffffff);
  if (fixed && (!soft || overflow <= 0)) {
    // The panel itself is already present behind an empty or clipped edge.
    if (!header.sidebar)
      u.fill(bar, background);
  } else if (soft) {
    Glass g{bar.x, bottom ? bar.y - 28 : bar.y, bar.w, bar.h + 28, 0};
    g.scrollEdge = true;
    g.bottomEdge = bottom;
    g.sidebar = header.sidebar;
    g.tint[3] = std::clamp(overflow / 12.f, 0.f, 1.f);
    g.lens = g.shadow = g.rim = 0;
    g.blur = 4;
    const auto c = ImGui::ColorConvertU32ToFloat4(background);
    g.tint[0] = c.x;
    g.tint[1] = c.y;
    g.tint[2] = c.z;
    u.draw->PushClipRect({g.x, g.y}, {bar.max().x, g.y + g.h}, true);
    u.glass(g);
    u.draw->PopClipRect();
  }
  if (draw) {
    // Keep input inside the toolbar. A soft edge lets the foreground's
    // shadows decay into the document, still bounded by the parent viewport.
    const auto lo = u.draw->GetClipRectMin(), hi = u.draw->GetClipRectMax();
    ImGui::PushClipRect(bar.min(), bar.max(), true);
    if (soft)
      u.draw->PushClipRect(lo, hi);
    ImGui::PushID(bottom ? "footer" : "header");
    draw(bar);
    ImGui::PopID();
    if (soft)
      u.draw->PopClipRect();
    ImGui::PopClipRect();
  }
}

void scroll(Context &u, const char *id, Rect r, float height, ScrollState &s,
            const std::function<void(float)> &body, const ScrollHeader &header,
            const ScrollFooter &footer) {
  if (r.w <= 0 || r.h <= 0)
    return;
  ImGui::PushID(id);
  float limit = std::max(0.f, height - r.h);
  if (ImGui::IsMouseHoveringRect(r.min(), r.max()) && ImGui::GetIO().MouseWheel) {
    float wheel = ImGui::GetIO().MouseWheel;
    if (u.theme.reduceMotion)
      s.y -= wheel * 32;
    else
      s.velocity -= wheel * 320;
  }
  if (u.theme.reduceMotion)
    s.velocity = 0;
  auto decay = std::exp(-10 * u.delta);
  s.y += s.velocity * (1 - decay) / 10;
  s.velocity *= decay;
  if (s.y < 0 || s.y > limit) {
    s.y = std::clamp(s.y, 0.f, limit);
    s.velocity = 0;
  }
  const float top = std::clamp(header.height, 0.f, r.h);
  const bool fixed = header.mode != HeaderMode::ScrollWithContent;
  const float inset = fixed ? top : 0;
  const float bottom = std::clamp(footer.height, 0.f, r.h - inset);
  const bool soft = header.mode == HeaderMode::Blur && !u.theme.opaque && !u.theme.contrast &&
                    u.glassCallback;
  ImGui::PushClipRect(r.min(), r.max(), true);
  if (inset + bottom > 0) {
    // Occluded rows may contribute pixels, but must not receive toolbar clicks.
    const auto lo = u.draw->GetClipRectMin(), hi = u.draw->GetClipRectMax();
    ImGui::PushClipRect({r.x, r.y + inset}, {r.max().x, r.max().y - bottom}, true);
    if (soft)
      u.draw->PushClipRect(lo, hi);
  }
  body(s.y);
  if (inset + bottom > 0) {
    if (soft)
      u.draw->PopClipRect();
    ImGui::PopClipRect();
  }
  drawScrollEdge(u, r, header, top, s.y, soft, header.draw, false);
  drawScrollEdge(u, r, header, bottom, limit - s.y, soft, footer.draw, true);
  const float track = r.h - inset - bottom;
  if (limit > 0 && track > 18) {
    float thumb = std::max(18.f, track * track / (track + limit));
    Rect knob{r.x + r.w - 9, r.y + inset + s.y * (track - thumb) / limit, 7, thumb};
    auto h = u.hit("bar", knob, "scrollbar");
    if (h.down) {
      s.y = std::clamp(s.y + ImGui::GetIO().MouseDelta.y * limit / (track - thumb), 0.f, limit);
      s.velocity = 0;
    }
    if (h.down || std::abs(s.velocity) > 1 ||
        (header.sidebar ? h.over : ImGui::IsMouseHoveringRect(r.min(), r.max())))
      u.fill(knob, rgb(u.theme.dark ? 0xffffff : 0, h.down ? 130 : 72), 4);
  }
  ImGui::PopClipRect();
  ImGui::PopID();
}
bool table(Context &u, const char *id, Rect r, std::vector<Row> &rows, int &current,
           ScrollState &state, bool reorder) {
  std::vector<int> visible;
  int hidden = INT_MAX;
  for (int i = 0; i < rows.size(); i++) {
    auto &item = rows[i];
    if (item.level > hidden)
      continue;
    hidden = INT_MAX;
    visible.push_back(i);
    if (!item.expanded)
      hidden = item.level;
  }
  bool change = false;
  if (visible.empty()) {
    u.text(r, "No items", 14, u.theme.muted(), true);
    return false;
  }
  int from = -1, to = -1;
  scroll(u, id, r, visible.size() * 32, state, [&](float y) {
    for (int v = 0; v < visible.size(); v++) {
      int i = visible[v];
      auto &row = rows[i];
      Rect b{r.x, r.y + v * 32 - y, r.w - 12, 31};
      if (b.y + 31 < r.y || b.y >= r.max().y)
        continue;
      ImGui::PushID(i);
      bool parent = i + 1 < rows.size() && rows[i + 1].level > row.level;
      float left = b.x + row.level * 18;
      auto h = u.hit("row", {left + 19, b.y, b.w - 19 - row.level * 18, 31}, "row",
                     row.title.c_str());
      if (h.clicked) {
        current = i;
        change = true;
      }
      if (current == i || h.over || v % 2)
        u.fill(b,
               current == i ? u.theme.accent
                            : rgb(u.theme.dark ? 0xffffff : 0, h.over ? 17 : 7),
               6);
      if (parent)
        disclosure(u, "expand", {left + 1, b.y + 6, 18, 18}, row.expanded);
      u.text({left + 22, b.y, b.w * .6f - row.level * 18 - 22, 31}, row.title, 13,
             current == i ? rgb(0xffffff) : 0);
      u.text({b.x + b.w * .62f, b.y, b.w * .36f, 31}, row.detail, 12,
             current == i ? rgb(0xffffff) : u.theme.muted());
      if (reorder && ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip)) {
        ImGui::SetDragDropPayload("macui.row", &i, sizeof i);
        ImGui::EndDragDropSource();
      }
      if (reorder && ImGui::BeginDragDropTarget()) {
        if (auto data = ImGui::AcceptDragDropPayload(
                "macui.row", ImGuiDragDropFlags_AcceptBeforeDelivery |
                                 ImGuiDragDropFlags_AcceptNoDrawDefaultRect)) {
          u.fill({b.x, b.y, b.w, 2}, u.theme.accent);
          if (data->IsDelivery()) {
            from = *(const int *)data->Data;
            to = i;
          }
        }
        ImGui::EndDragDropTarget();
      }
      ImGui::PopID();
    }
  });
  if (from >= 0 && from < rows.size() && to != from) {
    auto item = rows[from];
    rows.erase(rows.begin() + from);
    current = to - (from < to);
    rows.insert(rows.begin() + current, item);
    change = true;
  }
  return change;
}
bool tabs(Context &u, const char *id, Rect r, const std::vector<std::string> &labels,
          int &current, bool path) {
  bool changed = false;
  ImGui::PushID(id);
  for (int i = 0; i < labels.size(); i++) {
    auto w = r.w / labels.size();
    Rect b{r.x + i * w, r.y, w, r.h};
    ImGui::PushID(i);
    auto h = u.hit("tab", b, path ? "link" : "tab", labels[i].c_str());
    ImGui::PopID();
    if (h.clicked) {
      current = i;
      changed = true;
    }
    if (!path && (i == current || h.over))
      u.fill(b.inset(1), i == current ? u.theme.face() : rgb(0, 9), 7);
    if (path && i)
      u.text({b.x, b.y, 12, b.h}, "›", 16, u.theme.muted());
    u.text(b, labels[i], 13, i == current ? u.theme.ink() : u.theme.muted(), true);
  }
  ImGui::PopID();
  return changed;
}
bool collection(Context &u, const char *id, Rect r, const std::vector<std::string> &names,
                int &selected, int columns) {
  if (columns <= 0 || names.empty())
    return false;
  bool changed = false;
  ImGui::PushID(id);
  float w = r.w / columns, h = r.h / ((names.size() + columns - 1) / columns);
  for (int i = 0; i < names.size(); i++) {
    Rect item{r.x + i % columns * w, r.y + i / columns * h, w, h};
    ImGui::PushID(i);
    auto hit = u.hit("item", item, "option", names[i].c_str());
    ImGui::PopID();
    if (hit.clicked) {
      selected = i;
      changed = true;
    }
    if (hit.over || i == selected)
      u.fill(item.inset(2),
             i == selected ? (u.theme.accent & 0xffffff) | 0x30000000 : rgb(0, 12), 9);
    float x = item.x + w / 2 - 20, y = item.y + h / 2 - 22;
    u.fill({x, y, 18, 12}, rgb(0x28a9e9), 4);
    u.fill({x, y + 5, 40, 26}, rgb(0x54bcfa), 5);
    u.text({item.x, y + 34, w, 20}, names[i], 12, 0, true);
  }
  ImGui::PopID();
  return changed;
}
enum class Attachment { Button, Pointer, Submenu };
static int popup(Context &u, const char *id, const std::vector<Command> &items, Rect anchor,
                 Attachment where, bool opening, bool preferLeft = false) {
  if (!ImGui::IsPopupOpen(id))
    return 0;
  int result = 0;
  float height = 10;
  for (auto &i : items)
    height += i.label.empty() ? 9 : 27;
  auto area = detail::popupArea();
  ImVec2 size{218, height};
  auto panel = where == Attachment::Button    ? detail::dropdown(area, anchor, size)
               : where == Attachment::Pointer ? detail::atPointer(area, anchor.min(), size)
                                              : detail::beside(area, anchor, size, preferLeft);
  if (detail::Popup menu{u, id, panel, height, opening, 14}) {
    auto p = menu.bounds;
    const float width = std::max(1.f, p.w - 10);
    const bool preferLeftChild = where == Attachment::Submenu && p.x < anchor.x;
    const Rect attachment{p.x + 3, p.y, p.w - 6, 27};
    const bool opensLeft = detail::beside(area, attachment, size, preferLeftChild).x < p.x;
    float y = menu.top + 5;
    int n = 0;
    for (auto &i : items) {
      if (i.label.empty()) {
        separator(u, {p.x + 12, y + 4, p.w - 24, 1});
        y += 9;
        continue;
      }
      ImGui::PushID(n++);
      auto b = Rect{p.x + 5, y, width, 27};
      bool save = u.disabled;
      u.disabled |= i.disabled;
      auto h = u.hit("action", b, "menuitem", i.label.c_str());
      u.disabled = save;
      if (h.over || h.focus)
        u.fill(b, u.theme.accent, 7);
      Color col = i.disabled            ? u.theme.muted()
                  : (h.over || h.focus) ? rgb(0xffffff)
                                        : u.theme.ink();
      u.text({p.x + 26, y, std::max(1.f, p.w - 79), 27}, i.label, 13, col);
      if (i.checked)
        u.text({p.x + 11, y, 16, 27}, "✓", 12, col);
      u.text({p.max().x - 51, y, 45, 27},
             i.children.empty() ? i.shortcut : (opensLeft ? "  ‹" : "  ›"), 12, col, true);
      if (h.clicked) {
        if (i.children.empty()) {
          result = i.action;
          ImGui::CloseCurrentPopup();
        } else
          ImGui::OpenPopup("sub");
      }
      if (!i.children.empty())
        if (auto a = popup(u, "sub", i.children, {attachment.x, y - 5, attachment.w, 27},
                           Attachment::Submenu, h.clicked, preferLeftChild)) {
          result = a;
          ImGui::CloseCurrentPopup();
        }
      ImGui::PopID();
      y += 27;
    }
  }
  return result;
}
int commands(Context &u, const char *id, Rect r, const std::vector<Command> &items,
             bool contextMenu) {
  ImGui::PushID(id);
  bool show = false;
  if (contextMenu)
    show =
        !u.disabled && ImGui::IsMouseHoveringRect(r.min(), r.max()) && ImGui::IsMouseClicked(1);
  else {
    auto hit = u.hit("pull", r, "menu button", id);
    show = hit.clicked;
    bezel(u.draw, r, u.theme.face());
    if (hit.down)
      bezel(u.draw, r, rgb(0, 26));
    u.text({r.x + 12, r.y, r.w - 30, r.h}, id, 13,
           u.disabled ? u.theme.muted() : u.theme.ink());
    float x = r.max().x - 14, y = r.y + r.h / 2;
    for (int d : {-1, 1})
      u.draw->AddLine({x + d * 3, y - 1}, {x, y + 1.5f}, u.theme.ink(), 1.4f);
  }
  if (contextMenu) {
    // Keep the original click point as the pointer travels through the menu.
    auto *storage = ImGui::GetStateStorage();
    auto x = ImGui::GetID("x"), y = ImGui::GetID("y");
    if (show) {
      storage->SetFloat(x, ImGui::GetMousePos().x);
      storage->SetFloat(y, ImGui::GetMousePos().y);
    }
    r = {storage->GetFloat(x), storage->GetFloat(y), 0, 0};
  }
  if (show)
    ImGui::OpenPopup("popup");
  int result =
      popup(u, "popup", items, r, contextMenu ? Attachment::Pointer : Attachment::Button, show);
  ImGui::PopID();
  return result;
}
int dialog(Context &u, const char *id, bool &open, Presentation mode, const std::string &title,
           const std::string &message, const std::string &confirm) {
  if (!open)
    return 0;
  if (!ImGui::IsPopupOpen(id))
    ImGui::OpenPopup(id);
  auto screen = ImGui::GetIO().DisplaySize;
  bool sheet = mode == Presentation::Sheet;
  float w = sheet ? 460 : 340, h = 184;
  ImVec2 pos{(screen.x - w) / 2, sheet ? 40 : (screen.y - h) / 2};
  ImGui::SetNextWindowPos(pos);
  ImGui::SetNextWindowSize({w, h});
  int response = 0;
  if (ImGui::BeginPopup(id, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground |
                                ImGuiWindowFlags_NoMove)) {
    auto old = u.draw;
    u.draw = ImGui::GetWindowDrawList();
    u.draw->PushClipRectFullScreen();
    if (mode != Presentation::Panel)
      u.fill({0, 0, screen.x, screen.y}, rgb(0, 50));
    u.glass({pos.x, pos.y, w, h, 22});
    u.text({pos.x + 15, pos.y + 28, w - 30, 26}, title, 17, 0, true);
    u.text({pos.x + 15, pos.y + 64, w - 30, 36}, message, 13, 0, true);
    if (mode != Presentation::Information &&
        u.button("cancel", {pos.x + 20, pos.y + 126, (w - 50) / 2, 31}, "Cancel"))
      response = -1;
    if (u.button("confirm",
                 {pos.x + (mode == Presentation::Information ? w / 4 + 13 : w / 2 + 5),
                  pos.y + 126, (w - 50) / 2, 31},
                 confirm, Style::Prominent) ||
        ImGui::IsKeyPressed(ImGuiKey_Enter))
      response = 1;
    if (ImGui::IsKeyPressed(ImGuiKey_Escape))
      response = -1;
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
