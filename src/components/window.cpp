#include "popup.hpp"
#include "traffic.hpp"
#include <macui/icons.hpp>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <numbers>
#include <macui/field.hpp>
#include <macui/window.hpp>

namespace MacUI {
namespace {
Color light(Context &u, unsigned normal, unsigned dark) {
  return rgb(u.theme.dark ? dark : normal);
}
Color scaleColor(unsigned v, float k) {
  auto ch = [&](int shift) {
    return static_cast<unsigned>(std::clamp(std::lround(((v >> shift) & 255) * k), 0l, 255l));
  };
  return IM_COL32(ch(16), ch(8), ch(0), 255);
}
void line(Context &u, float x, float y, float dx, float dy, Color c, float w = 1.45f) {
  u.draw->AddLine({x, y}, {x + dx, y + dy}, c, w);
}
void capsule(ImDrawList *d, ImVec2 a, ImVec2 b, float r, Color c) {
  constexpr float pi = std::numbers::pi_v<float>;
  const float t = std::atan2(b.y - a.y, b.x - a.x);
  d->PathArcTo(a, r, t + .5f * pi, t + 1.5f * pi, 8);
  d->PathArcTo(b, r, t - .5f * pi, t + .5f * pi, 8);
  d->PathFillConvex(c);
}
} // namespace
// AppKit 25F84, 1× standardWindowButton frames converted to window coordinates.
// Color-managed sRGB circle, rim and hover glyph samples.
WindowAction trafficLights(Context &u, const char *id, ImVec2 first, bool zoomed,
                           bool interactive) {
  ImGui::PushID(id);
  auto action = detail::traffic(u, first, zoomed, 1, true, interactive);
  ImGui::PopID();
  return action;
}

WindowAction detail::traffic(Context &u, ImVec2 first, bool zoomed, float opacity, bool allowZoom,
                             bool interactive) {
  auto fade = [opacity](Color c) {
    return (c & ~IM_COL32_A_MASK) | (unsigned((c >> IM_COL32_A_SHIFT) * opacity) << IM_COL32_A_SHIFT);
  };
  static constexpr unsigned center[] = {0xff5c5f, 0xfac800, 0x34c759},
                            rim[] = {0xf90f15, 0xf2ae00, 0x00ad0b},
                            symbol[] = {0x8b2e30, 0x886c00, 0x186c2d};
  bool hover = interactive && u.pointerAvailable("##lights") &&
      ImGui::IsMouseHoveringRect({first.x - 8, first.y - 8}, {first.x + 54, first.y + 8}) &&
      !u.disabled;
  WindowAction action = WindowAction::None;
  for (int i = 0; i < 3; ++i) {
    float x = first.x + 23 * i, y = first.y;
    bool disabled = u.disabled;
    u.disabled |= i == 2 && !allowZoom;
    Hit h{};
    if (interactive) {
      const char *name = i == 0 ? "Close" : i == 1 ? "Minimize" : zoomed ? "Restore" : "Zoom";
      h = u.hit(name, {x - 7, y - 7, 14, 14});
    }
    bool active = (u.theme.active || hover) && !u.disabled;
    float press = h.down ? .825f : 1.f;
    u.draw->AddCircleFilled(
        {x, y}, 7, fade(active ? scaleColor(rim[i], press) : light(u, 0xcecece, 0x4e4e4e)), 32);
    u.draw->AddCircleFilled(
        {x, y}, 6, fade(active ? scaleColor(center[i], press) : light(u, 0xdcdcdc, 0x414141)), 32);
    if (!active && h.down)
      u.draw->AddCircleFilled({x, y}, 7, fade(rgb(0, 40)), 32);
    if (hover || u.theme.contrast) {
      Color c = fade(active ? scaleColor(symbol[i], press) : light(u, 0x5f5f5f, 0xaaaaae));
      if (i == 0) {
        for (float s : {-1.f, 1.f})
          capsule(u.draw, {x - 2.4f, y - 2.4f * s}, {x + 2.4f, y + 2.4f * s}, 1.02f, c);
      } else if (i == 1) {
        capsule(u.draw, {x - 2.97f, y}, {x + 2.97f, y}, 1.f, c);
      } else if (zoomed) {
        for (float d : {-1.f, 1.f})
          u.draw->AddTriangleFilled({x + d * 3.3f, y + d * .2f}, {x + d * .2f, y + d * 3.3f},
                                    {x + d * .2f, y + d * .2f}, c);
      } else {
        constexpr float pi = std::numbers::pi_v<float>;
        for (int s : {0, 1}) {
          const float d = s ? 1.f : -1.f, a = s ? 0.f : pi;
          u.draw->PathLineTo({x + d * 3, y - d * 2});
          u.draw->PathArcTo({x + d * 1.6f, y + d * 1.6f}, 1.4f, a, a + .5f * pi, 6);
          u.draw->PathLineTo({x - d * 2, y + d * 3});
          u.draw->PathFillConvex(c);
        }
      }
    }
    u.disabled = disabled;
    if (h.clicked)
      action = i == 0   ? WindowAction::Close
               : i == 1 ? WindowAction::Minimize
               : zoomed ? WindowAction::Restore
                        : WindowAction::Zoom;
  }
  return action;
}
namespace {
std::string fold(std::string s) {
  for (auto &c : s)
    c = char(std::tolower(static_cast<unsigned char>(c)));
  return s;
}
void fileIcon(Context &u, ImVec2 p, bool folder, float k) {
  if (folder) {
    u.fill({p.x, p.y, 7 * k, 5 * k}, rgb(0x1688cc), 1.5f * k);
    u.fill({p.x, p.y + 2 * k, 16 * k, 11 * k}, rgb(0x4db3fa), 2 * k);
  } else {
    Rect a{p.x + 3 * k, p.y - k, 11 * k, 15 * k};
    u.fill(a, rgb(0xffffff), 2 * k);
    u.outline(a, rgb(0xaab4c4), 2 * k);
    for (int i = 1; i <= 3; i++)
      line(u, p.x + 5 * k, p.y + i * 3 * k, 6 * k, 0, rgb(0x9ca8bb), k);
  }
}
} // namespace
WindowLayout window(Context &u, const char *id, Rect desktop, Window &state,
                    const std::string &title, bool unified, ImVec2 minimum) {
  WindowLayout result;
  if (!state.visible || state.minimized || desktop.w < 160 || desktop.h < 96)
    return result;
  ImGui::PushID(id);
  auto &a = state.frame;
  if (a.w <= 0 || a.h <= 0)
    a = {0, 0, desktop.w, desktop.h};
  a.w = std::clamp(a.w, std::min(std::max(160.f, minimum.x), desktop.w), desktop.w);
  a.h = std::clamp(a.h, std::min(std::max(96.f, minimum.y), desktop.h), desktop.h);
  a.x = std::clamp(a.x, 0.f, desktop.w - a.w);
  a.y = std::clamp(a.y, 0.f, desktop.h - a.h);
  Rect r = state.zoomed ? desktop : Rect{desktop.x + a.x, desktop.y + a.y, a.w, a.h};
  float h = unified ? 66 : 32, first = unified ? 26 : 16;
  for (int i = 13; i > 0; --i) {
    auto shadow = r.inset(-i);
    shadow.y += 4;
    u.fill(shadow, rgb(0, 3), 16 + i);
  }
  u.fill(r, light(u, 0xffffff, 0x222223), 16);
  u.outline(r, light(u, 0xd5d5d7, 0x48484a), 16);
  if (unified)
    u.glass({r.x + 8, r.y + 8, r.w - 16, h - 16, 21});
  else
    separator(u, {r.x, r.y + h - 1, r.w, 1});
  auto &action = result.action;
  action = detail::traffic(u, {r.x + first, r.y + first}, state.zoomed);
  Rect handle{r.x + first + 62, r.y, r.w - 2 * (first + 62), h};
  if (handle.w > 0) {
    auto drag = u.hit("Title", handle, "titlebar", title.c_str());
    if (drag.over && ImGui::IsMouseDoubleClicked(0))
      action = state.zoomed ? WindowAction::Restore : WindowAction::Zoom;
    else if (drag.down && !state.zoomed && ImGui::IsMouseDragging(0)) {
      a.x += ImGui::GetIO().MouseDelta.x;
      a.y += ImGui::GetIO().MouseDelta.y;
      action = WindowAction::Move;
    }
    u.text(handle, title, 13, u.theme.active ? u.theme.ink() : u.theme.muted(), true);
  }
  if (!state.zoomed) {
    Rect grip{r.x + r.w - 20, r.y + r.h - 20, 18, 18};
    auto g = u.hit("Resize", grip, "grip");
    if (g.over || g.down)
      ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNWSE);
    if (g.down && ImGui::IsMouseDragging(0)) {
      a.w = std::max(1.f, std::min(desktop.w - a.x, a.w + ImGui::GetIO().MouseDelta.x));
      a.h = std::max(1.f, std::min(desktop.h - a.y, a.h + ImGui::GetIO().MouseDelta.y));
      action = WindowAction::Resize;
    }
    icons().draw(u, "window.resize.grip", grip, u.theme.muted());
  }
  if (action == WindowAction::Close)
    state.visible = false;
  if (action == WindowAction::Minimize)
    state.minimized = true;
  if (action == WindowAction::Zoom || action == WindowAction::Restore)
    state.zoomed = !state.zoomed;
  if (state.visible && !state.minimized) {
    if (unified)
      result.toolbar = {r.x + r.w - 88, r.y + 18, 72, 30};
    result.content = {r.x + 1, r.y + h, r.w - 2, r.h - h - 1};
  }
  ImGui::PopID();
  return result;
}

bool toolbarButton(Context &u, const char *id, Rect r, Tool tool, bool enabled, bool selected) {
  auto disabled = u.disabled;
  u.disabled |= !enabled;
  auto h = u.hit(id, r, "button", id);
  Color c = u.disabled ? u.theme.muted() : u.theme.ink();
  if (!enabled)
    c = (c & 0xffffff) | 0x66000000;
  if (h.over || h.down || selected)
    u.fill(r, rgb(u.theme.dark ? 0xffffff : 0, h.down ? 48 : selected ? 30 : 16), 8);
  auto x = r.x + r.w * .5f - .5f, y = r.y + r.h * .5f - .5f;
  if (tool == Tool::Back || tool == Tool::Forward) {
    int s = tool == Tool::Back ? 1 : -1;
    for (int i : {-1, 1})
      line(u, x - 3 * s, y, 6 * s, i * 6, c, 1.8f);
  } else if (tool == Tool::Up) {
    line(u, x, y - 6, 0, 12, c);
    for (int i : {-1, 1})
      line(u, x, y - 6, 5 * i, 5, c);
  } else if (tool == Tool::Grid) {
    for (int i : {-1, 1})
      for (int j : {-1, 1})
        u.outline({x + i * 4 - 2, y + j * 4 - 2, 5, 5}, c, 1);
  } else if (tool == Tool::List) {
    for (int i : {-4, 0, 4}) {
      line(u, x - 3, y + i, 10, 0, c);
      line(u, x - 7, y + i, 1, 0, c);
    }
  } else {
    u.outline({x - 7, y - 6, 15, 13}, c, 2);
    line(u, x - 2, y - 5, 0, 11, c);
  }
  u.disabled = disabled;
  return h.clicked;
}

NavigationAction navigation(Context &u, const char *id, Rect r, bool canBack, bool canForward) {
  if (r.w <= 0 || r.h <= 0)
    return NavigationAction::None;

  // User's dark toolbar crop: [13,86) x [17,53), 1 x 20 divider.
  const float scale = std::min(r.w / 73, r.h / 36);
  const float mid = r.x + r.w / 2, radius = r.h / 2;
  ImGui::PushID(id);
  const bool disabled = u.disabled;
  Hit hits[2];
  for (int i = 0; i < 2; ++i) {
    u.disabled = disabled || !(i ? canForward : canBack);
    hits[i] = u.hit(i ? "Forward" : "Back", {i ? mid : r.x, r.y, r.w / 2, r.h});
  }
  u.disabled = disabled;
  if (u.glassCallback && !u.theme.opaque) {
    Glass plate{r.x, r.y, r.w, r.h, radius};
    plate.capsule = true;
    plate.lens = radius;
    plate.press = u.animate(ImGui::GetID("plate"), hits[0].down || hits[1].down);
    u.glass(plate);
  } else {
    u.glassBarrier({r.x,r.y,r.w,r.h,radius});
    u.fill(r, light(u, 0xf4f4f7, 0x262724), radius);
    u.outline(r, light(u, 0xdcdcdc, 0x3e403b), radius);
  }
  for (const Hit &hit : hits)
    u.onGlass(hit.id);
  if (u.theme.contrast)
    u.outline(r, u.theme.ink(), radius);

  NavigationAction result = NavigationAction::None;
  for (bool back : {true, false}) {
    const Rect half{back ? r.x : mid, r.y, r.w / 2, r.h};
    u.disabled = disabled || !(back ? canBack : canForward);
    auto hit = hits[back ? 0 : 1];
    if (!u.disabled && hit.clicked)
      result = back ? NavigationAction::Back : NavigationAction::Forward;

    const float target = hit.down ? 48 : hit.over ? 16 : 0;
    const float alpha = u.animate(hit.id, u.disabled ? 0 : target);
    if (!u.disabled && alpha > 0) {
      u.draw->PushClipRect(half.min(), half.max(), true);
      u.fill(r.inset(scale), rgb(u.theme.dark ? 0xffffff : 0, std::min(alpha, 255.f)), radius);
      u.draw->PopClipRect();
    }
    // Rounded stroke fit to the two sampled chevrons, in capsule coordinates.
    const auto ink = u.disabled
                         ? (u.theme.contrast ? u.theme.muted() : light(u, 0xb9b9b9, 0x5e5f5c))
                         : light(u, 0x222222, 0xe9e9e9);
    const float x = half.x + half.w / 2 - .45f * scale;
    const float y = half.y + half.h / 2 - .08f * scale;
    const float dx = (back ? 1 : -1) * 3.225f * scale, dy = 6.225f * scale;
    const ImVec2 vertices[] = {{x + dx, y - dy}, {x - dx, y}, {x + dx, y + dy}};
    u.draw->AddPolyline(vertices, 3, ink, 1.66f * scale);
    for (int end : {0, 2})
      u.draw->AddCircleFilled(vertices[end], .83f * scale, ink, 12);
  }
  u.disabled = disabled;
  ImGui::PopID();
  u.fill({mid - .5f * scale, r.y + r.h / 2 - 10 * scale, scale, 20 * scale},
         u.theme.contrast ? u.theme.muted() : rgb(u.theme.dark ? 0xffffff : 0, 24));
  return result;
}

int menuBar(Context &u, const char *id, Rect bar, std::span<const Menu> menus) {
  ImGui::PushID(id);
  u.fill(bar, light(u, 0xfafafa, 0x313133), 6);
  float x = bar.x + 4;
  int result = 0;
  for (const auto &menu : menus) {
    auto w = std::ceil(ImGui::GetFont()->CalcTextSizeA(13, 1e5, 0, menu.name.c_str()).x) + 24;
    if (x + w > bar.x + bar.w)
      break;
    ImGui::PushID(menu.name.c_str());
    Rect b{x, bar.y, w, bar.h};
    auto hit = u.hit("menu", b, "menu", menu.name.c_str());
    if (hit.clicked)
      ImGui::OpenPopup("items");
    if (hit.over || ImGui::IsPopupOpen("items"))
      u.fill(b, light(u, 0xdedee2, 0x535358), 5);
    u.text(b, menu.name, 13, 0, true);
    float height = 12;
    for (auto &cmd : menu.items)
      height += cmd.label.empty() ? 9 : 26;
    auto panel = detail::dropdown(detail::popupArea(), b, {208, height}, 0);
    if (detail::Popup dropdown{u, "items", panel, height, hit.clicked, 13}) {
      auto pos = dropdown.bounds;
      float y = dropdown.top + 6;
      for (const auto &cmd : menu.items) {
        if (cmd.label.empty()) {
          separator(u, {pos.x + 10, y + 4, pos.w - 20, 1});
          y += 9;
          continue;
        }
        auto before = u.disabled;
        u.disabled |= cmd.disabled;
        Rect row{pos.x + 5, y, std::max(1.f, pos.w - 10), 26};
        auto h = u.hit(cmd.label.c_str(), row, "menuitem");
        auto hi = h.over || (h.focus && ImGui::GetIO().NavVisible);
        if (hi)
          u.fill(row, u.theme.accent, 6);
        auto ink = u.disabled ? u.theme.muted() : hi ? rgb(0xffffff) : u.theme.ink();
        if (cmd.checked)
          u.text({row.x + 4, y, 16, 26}, "✓", 12, ink);
        u.text({row.x + 21, y, std::max(1.f, pos.w - 78), 26}, cmd.label, 13, ink);
        u.text({pos.max().x - 52, y, 45, 26}, cmd.shortcut, 12, ink, true);
        if (h.clicked) {
          result = cmd.action;
          ImGui::CloseCurrentPopup();
        }
        u.disabled = before;
        y += 26;
      }
    }
    ImGui::PopID();
    x += w;
  }
  ImGui::PopID();
  return result;
}
void fileChooser(Context &u, const char *id, Rect r, FileSelection &s,
                 std::span<const FileItem> items, const FileHandler &callback) {
  if (r.w < 460 || r.h < 220)
    return;
  ImGui::PushID(id);
  auto find = [&](const std::string &key) -> const FileItem * {
    for (auto &f : items)
      if (f.key == key)
        return &f;
    return nullptr;
  };
  auto go = [&](std::string next, bool remember = true) {
    if (remember) {
      s.back.push_back(s.directory);
      s.forward.clear();
    }
    s.directory = next;
    s.selected.clear();
    s.filter.clear();
    s.scroll = {};
  };
  if (!s.directory.empty() && !find(s.directory))
    go("", false);
  auto history = [&](auto &src, auto &dest) {
    if (src.empty())
      return;
    dest.push_back(s.directory);
    go(src.back(), false);
    src.pop_back();
  };
  float x = r.x + 14, y = r.y + 6;
  auto action = navigation(u, "history", {x, y, 55, 26}, !s.back.empty(), !s.forward.empty());
  if (action == NavigationAction::Back)
    history(s.back, s.forward);
  if (action == NavigationAction::Forward)
    history(s.forward, s.back);
  auto dir = find(s.directory);
  if (toolbarButton(u, "Parent", {x + 56, y, 27, 26}, Tool::Up, dir != nullptr) && dir)
    go(dir->parent);
  dir = find(s.directory);
  u.text({x + 93, y, r.w - 334, 26}, dir ? dir->name : "All folders", 13);
  if (toolbarButton(u, "List", {r.x + r.w - 220, y, 27, 26}, Tool::List, true, !s.grid))
    s.grid = false;
  if (toolbarButton(u, "Grid", {r.x + r.w - 192, y, 27, 26}, Tool::Grid, true, s.grid))
    s.grid = true;
  if (field(u, "Files", {r.x + r.w - 158, y + 1, 140, 24}, s.filter, Field::Search, "Search")) {
    s.scroll = {};
    s.selected.clear();
  }
  const auto query = fold(s.filter);
  std::vector<const FileItem *> entries;
  for (auto &item : items)
    if (item.parent == s.directory && fold(item.name).find(query) != std::string::npos)
      entries.push_back(&item);
  Rect list{r.x + 10, r.y + 42, r.w - 20, r.h - 97};
  auto cols = s.grid ? std::max(1, int(list.w - 12) / 126) : 1;
  float width = (list.w - 12) / cols, step = s.grid ? 82 : 28;
  separator(u, {list.x, list.y - 4, list.w, 1});
  separator(u, {list.x, list.y + list.h + 4, list.w, 1});
  if (entries.empty())
    u.text(list, "No items", 13, u.theme.muted(), true);
  bool activate = false;
  scroll(u, "contents", list, step * ((entries.size() + cols - 1) / cols), s.scroll,
         [&](float offset) {
           for (int i = 0; i < entries.size(); ++i) {
             const auto &item = *entries[i];
             Rect row{list.x + width * (i % cols), list.y - offset + step * (i / cols), width,
                      step};
             if (row.y + step < list.y || row.y > list.y + list.h)
               continue;
             ImGui::PushID(item.key.c_str());
             auto h = u.hit("entry", row, "option", item.name.c_str());
             ImGui::PopID();
             bool twice = h.over && ImGui::IsMouseDoubleClicked(0);
             if (h.clicked || twice)
               s.selected = item.key;
             if (twice || (h.focus && ImGui::IsKeyPressed(ImGuiKey_Enter) && !u.disabled)) {
               s.selected = item.key;
               activate = true;
             }
             bool chosen = s.selected == item.key;
             if (chosen || h.over || (!s.grid && i % 2))
               u.fill(row.inset(1),
                      chosen ? u.theme.accent
                             : rgb(u.theme.dark ? 0xffffff : 0, h.over ? 16 : 7),
                      6);
             auto ink = chosen ? rgb(0xffffff) : u.theme.ink();
             if (s.grid) {
               fileIcon(u, {row.x + width / 2 - 20, row.y + 12}, item.folder, 2.5f);
               u.text({row.x + 4, row.y + 52, width - 8, 23}, item.name, 12, ink, true);
             } else {
               fileIcon(u, {row.x + 10, row.y + 8}, item.folder, 1);
               u.text({row.x + 36, row.y, width - 195, step}, item.name, 13, ink);
               u.text({row.x + width - 148, row.y, 144, step},
                      item.folder ? "Folder" : item.kind, 12, chosen ? ink : u.theme.muted());
             }
           }
         });
  auto selected = find(s.selected);
  if (selected && std::find(entries.begin(), entries.end(), selected) == entries.end())
    selected = nullptr;
  float bottom = r.y + r.h - 38;
  u.text({x + 4, bottom, r.w - 235, 24},
         selected ? selected->name : std::to_string(entries.size()) + " items", 12,
         u.theme.muted());
  auto cancel = u.button("cancel", {r.x + r.w - 189, bottom, 78, 24}, "Cancel");
  auto before = u.disabled;
  u.disabled |= !selected;
  activate |= u.button("open", {r.x + r.w - 100, bottom, 78, 24}, "Open", Style::Prominent);
  u.disabled = before;
  ImGui::PopID();
  if (cancel) {
    s.selected.clear();
    if (callback)
      callback(FileAction::Cancel, {});
  } else if (activate && selected && !before) {
    if (selected->folder)
      go(selected->key);
    else if (callback) {
      auto key = selected->key;
      callback(FileAction::Open, key);
    }
  }
}
} // namespace MacUI
