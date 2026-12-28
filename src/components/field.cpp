#include <algorithm>
#include <cctype>
#include <cmath>
#include <imgui_internal.h> // PlatformImeData, UTF-8 codec and arrow navigation cancellation.
#include <macui/field.hpp>

namespace MacUI {
namespace {
using Index = std::size_t;
Index prev(const std::string &s, Index i) {
  if (i)
    --i;
  while (i && (s[i] & 0xc0) == 0x80)
    --i;
  return i;
}
Index next(const std::string &s, Index i) {
  if (i < s.size())
    ++i;
  while (i < s.size() && (s[i] & 0xc0) == 0x80)
    ++i;
  return i;
}
bool space(const std::string &s, Index i) {
  return i < s.size() && std::isspace(static_cast<unsigned char>(s[i]));
}
Index word(const std::string &s, Index i, int dir) {
  if (dir < 0) {
    while (i && space(s, prev(s, i)))
      i = prev(s, i);
    while (i && !space(s, prev(s, i)))
      i = prev(s, i);
  } else {
    while (i < s.size() && space(s, i))
      i = next(s, i);
    while (i < s.size() && !space(s, i))
      i = next(s, i);
  }
  return i;
}
bool numeric(const std::string &v) {
  bool point = false;
  for (Index i = 0; i < v.size(); ++i) {
    if (i == 0 && (v[i] == '-' || v[i] == '+'))
      continue;
    if (v[i] == '.' && !point) {
      point = true;
      continue;
    }
    if (v[i] < '0' || v[i] > '9')
      return false;
  }
  return true;
}
struct Layout {
  const std::string &s;
  float font, line;
  bool secure, multi;
  Index start(Index i) const {
    if (!multi || i == 0)
      return 0;
    auto p = s.rfind('\n', i - 1);
    return p == std::string::npos ? 0 : p + 1;
  }
  Index end(Index i) const { return multi ? std::min(s.find('\n', i), s.size()) : s.size(); }
  float width(Index a, Index b) const {
    if (secure) {
      float w = 0;
      for (; a < b; a = next(s, a))
        w += font * 8 / 13;
      return w;
    }
    return ImGui::GetFont()->CalcTextSizeA(font, FLT_MAX, 0, s.data() + a, s.data() + b).x;
  }
  float x(Index i) const { return width(start(i), i); }
  float y(Index i) const {
    return multi ? std::count(s.begin(), s.begin() + i, '\n') * line : 0;
  }
  Index nearest(float dx, float dy) const {
    Index i = 0;
    if (multi)
      for (; dy >= line; dy -= line) {
        auto n = end(i);
        if (n == s.size())
          break;
        i = n + 1;
      }
    const Index last = end(i);
    while (i < last) {
      const Index j = next(s, i);
      const float w = width(i, j);
      if (dx < w * .5f)
        break;
      i = j;
      dx -= w;
    }
    return i;
  }
};
} // namespace

bool field(Context &ui, const char *id, Rect r, std::string &value, Field kind,
           const char *placeholder) {
  if (!placeholder)
    placeholder = "";
  const bool secure = kind == Field::Secure,
             search = kind == Field::Search || kind == Field::SearchOnGlass,
             multi = kind == Field::Multiline;
  const auto &theme = ui.theme;
  const float scale = theme.size, fs = 13 * scale, line = 16 * scale,
              radius = multi    ? 0
                       : search ? r.h / 2
                                : 6 * scale;
  auto h = ui.hit(id, r,
                  search   ? "searchbox"
                  : secure ? "password"
                           : "textbox",
                  *placeholder ? placeholder : id);
  auto &io = ImGui::GetIO();
  auto store = ImGui::GetStateStorage();
  ImGui::PushID(id);
  const auto cursorKey = ImGui::GetID("caret"), anchorKey = ImGui::GetID("anchor"),
             activeKey = ImGui::GetID("editing"), sxKey = ImGui::GetID("scrollX"),
             syKey = ImGui::GetID("scrollY"), columnKey = ImGui::GetID("preferredX"),
             timeKey = ImGui::GetID("blink");
  ImGui::PopID();
  auto bound = [&](ImGuiID key) {
    Index i = std::min(value.size(), Index(store->GetInt(key, 0)));
    if (i < value.size() && (value[i] & 0xc0) == 0x80)
      i = prev(value, i);
    return i;
  };
  Index caret = bound(cursorKey), anchor = bound(anchorKey);
  float sx = store->GetFloat(sxKey), sy = store->GetFloat(syKey);
  const bool was = store->GetBool(activeKey);
  bool active = was && h.focus && !ui.disabled, changed = false;

  const bool click = h.over && ImGui::IsMouseClicked(0);
  const auto *g = ImGui::GetCurrentContext();
  const bool keyFocus =
      h.focus && ((g->NavJustMovedToIsTabbing && g->NavJustMovedToId == h.id) ||
                  (h.clicked && !ImGui::IsMouseReleased(0)));
  const float pad = (multi ? 5 : search ? 24 : 6) * scale;
  Rect clip{r.x + pad, r.y + (multi ? 0 : (r.h - line) / 2),
            std::max(1.f, r.w - pad - (search ? 21 : 6) * scale), multi ? r.h : line};
  Layout l{value, fs, line, secure, multi};
  // Up/down retains the horizontal target through short or empty lines.
  float preferredX = active ? store->GetFloat(columnKey, -1.f) : -1.f;
  auto move = [&](Index pos, bool extend, bool vertical = false) {
    if (!vertical)
      preferredX = -1.f;
    caret = pos;
    if (!extend)
      anchor = pos;
    store->SetFloat(timeKey, float(ui.time));
  };
  auto replace = [&](const std::string &text) {
    auto a = std::min(caret, anchor), n = std::max(caret, anchor) - a;
    if (kind == Field::Numeric && !numeric(std::string(value).replace(a, n, text)))
      return;
    changed |= value.compare(a, n, text) != 0;
    value.replace(a, n, text);
    move(a + text.size(), false);
  };
  if (keyFocus && !ui.disabled && !active) {
    active = true;
    anchor = 0;
    move(value.size(), true);
  }
  if (!ui.disabled && (click || (was && h.down && ImGui::IsMouseDragging(0)))) {
    active = true;
    if (click && search && io.MousePos.x > r.max().x - 20 * scale && !value.empty()) {
      anchor = 0;
      caret = value.size();
      replace("");
    } else {
      move(l.nearest(io.MousePos.x - clip.x + sx, io.MousePos.y - clip.y + sy),
           io.KeyShift || !click);
      if (click && io.MouseClickedCount[0] >= 3) {
        anchor = 0;
        move(value.size(), true);
      } else if (click && ImGui::IsMouseDoubleClicked(0)) {
        anchor = word(value, caret, -1);
        move(word(value, anchor, 1), true);
      }
    }
  } else if (ImGui::IsMouseClicked(0))
    active = false;
  auto key = [](ImGuiKey k) { return ImGui::IsKeyPressed(k); };
  const bool enter = key(ImGuiKey_Enter) || key(ImGuiKey_KeypadEnter);
  if (active && (key(ImGuiKey_Escape) || (!multi && enter)))
    active = false;
  if (active && !ui.disabled) {
    if (multi && enter)
      replace("\n");
    // ImGui maps the Command modifier to KeyCtrl on macOS.
    auto horizontal = [&](int direction) {
      if (io.KeyAlt)
        return word(value, caret, direction);
      if (io.KeyCtrl)
        return direction < 0 ? l.start(caret) : l.end(caret);
      return direction < 0 ? prev(value, caret) : next(value, caret);
    };
    if (io.KeyCtrl && key(ImGuiKey_A)) {
      anchor = 0;
      move(value.size(), true);
    }
    if (io.KeyCtrl && !secure && anchor != caret && (key(ImGuiKey_C) || key(ImGuiKey_X))) {
      auto start = std::min(caret, anchor);
      ImGui::SetClipboardText(value.substr(start, std::max(caret, anchor) - start).c_str());
      if (key(ImGuiKey_X))
        replace("");
    }
    if (io.KeyCtrl && key(ImGuiKey_V)) {
      if (auto p = ImGui::GetClipboardText()) {
        std::string pasted(p);
        std::erase_if(pasted, [&](unsigned char c) { return c < 32 && !(multi && c == '\n'); });
        if (!pasted.empty())
          replace(pasted);
      }
    }
    if (key(ImGuiKey_LeftArrow) || key(ImGuiKey_RightArrow) || key(ImGuiKey_UpArrow) ||
        key(ImGuiKey_DownArrow)) {
      ImGui::NavMoveRequestCancel();
      const int d = key(ImGuiKey_LeftArrow) ? -1 : key(ImGuiKey_RightArrow) ? 1 : 0;
      if (d) {
        Index pos = horizontal(d);
        if (!io.KeyShift && !io.KeyAlt && !io.KeyCtrl && caret != anchor)
          pos = d < 0 ? std::min(caret, anchor) : std::max(caret, anchor);
        move(pos, io.KeyShift);
      } else {
        const bool up = key(ImGuiKey_UpArrow);
        if (!multi || io.KeyCtrl)
          move(up ? 0 : value.size(), io.KeyShift);
        else {
          if (preferredX < 0)
            preferredX = l.x(caret);
          const bool atEdge = up ? l.start(caret) == 0 : l.end(caret) == value.size();
          const auto pos = atEdge
                               ? (up ? 0 : value.size())
                               : l.nearest(preferredX, l.y(caret) + (up ? -.5f : 1.5f) * line);
          move(pos, io.KeyShift, true);
        }
      }
    }
    if (key(ImGuiKey_Home) || key(ImGuiKey_End))
      ImGui::NavMoveRequestCancel();
    if (key(ImGuiKey_Home))
      move(l.start(caret), io.KeyShift);
    if (key(ImGuiKey_End))
      move(l.end(caret), io.KeyShift);
    if (key(ImGuiKey_Backspace) || key(ImGuiKey_Delete)) {
      if (caret == anchor)
        anchor = horizontal(key(ImGuiKey_Backspace) ? -1 : 1);
      replace("");
    }
    if (!io.KeyCtrl || io.KeyAlt) {
      for (auto ch : io.InputQueueCharacters)
        if (ch >= 32 && ch != 127 && !(ch >= 0xf700 && ch <= 0xf8ff)) {
          char buf[5];
          int n = ImTextCharToUtf8(buf, ch);
          replace(std::string(buf, n));
        }
    }
  }
  if (active) {
    sx = std::clamp(sx, std::max(0.f, l.x(caret) - clip.w + 1), l.x(caret));
    sy = std::max(0.f, std::min(l.y(caret), std::max(sy, l.y(caret) + line - clip.h)));
  } else
    sx = sy = 0;
  const float ox = clip.x - sx, oy = clip.y - sy;
  auto tint = [&](unsigned alpha) {
    return (theme.accent & ~IM_COL32_A_MASK) | (alpha << IM_COL32_A_SHIFT);
  };
  // See docs/native.md for the field colors and measured offsets.
  const auto border = theme.contrast ? theme.ink() : rgb(theme.dark ? 0x2c2c2c : 0xe3e3e3);
  if (kind == Field::SearchOnGlass && !theme.opaque && !theme.contrast && !ui.disabled) {
    // A filled focus plate would hide the filtered rows behind the field.
    const float stroke = active ? 3 * scale : 1;
    ui.outline(r.inset(-stroke / 2), active ? tint(155) : border, radius + stroke / 2, stroke);
    ui.fill(r, rgb(theme.dark ? 0x251e1e : 0xffffff, 160), radius);
  } else {
    if (active)
      ui.fill(r.inset(-3 * scale), tint(155), radius + 3 * scale);
    else if (!multi || theme.contrast)
      ui.fill(r.inset(-1), border, radius + 1);
    ui.fill(r,
            ui.disabled ? (theme.dark ? theme.face() : rgb(0xf7f7f7))
                        : rgb(theme.dark ? (multi ? 0x1e1e1e : 0x251e1e) : 0xffffff),
            radius);
  }
  if (search) {
    float x = r.x + 12 * scale, y = r.y + r.h * .5f - 1;
    ui.draw->AddCircle({x, y}, 4.5f * scale, theme.muted(), 20, 1.2f);
    ui.draw->AddLine({x + 3 * scale, y + 3 * scale}, {x + 7 * scale, y + 7 * scale},
                     theme.muted(), 1.5f);
    if (!value.empty()) {
      x = r.max().x - 12 * scale;
      y += 1;
      ui.draw->AddCircleFilled({x, y}, 6 * scale, theme.muted());
      for (int d : {-1, 1})
        ui.draw->AddLine({x - 2.5f * scale, y - 2.5f * d * scale},
                         {x + 2.5f * scale, y + 2.5f * d * scale}, rgb(0xffffff), 1.2f);
    }
  }
  ui.draw->PushClipRect(clip.min(), clip.max(), true);
  const auto ink = ui.disabled ? (theme.dark ? theme.muted() : rgb(0xb9b9b9))
                               : rgb(theme.dark ? 0xdedddd : 0x262626);
  if (value.empty())
    ui.text(clip, placeholder, fs, rgb(theme.dark ? 0x9d9999 : 0x808080));
  for (Index i = 0; i < value.size();) {
    Index stop = l.end(i);
    float y = oy + l.y(i);
    if (y + line > clip.y && y < clip.max().y) {
      Index a = std::max(i, std::min(caret, anchor)),
            b = std::min(stop, std::max(caret, anchor));
      if (active && b > a)
        ui.fill({ox + l.width(i, a), y, l.width(a, b), line}, tint(76));
      if (secure) {
        float x = ox + 4 * scale;
        for (Index j = i; j < stop; j = next(value, j), x += 8 * scale)
          ui.draw->AddCircleFilled({x, y + line * .5f}, 2.75f * scale, ink, 16);
        ui.baseline = y + line * .5f + 5 * scale;
      } else
        ui.text({ox, y, clip.w + sx, line}, value.substr(i, stop - i), fs, ink);
    }
    if (stop == value.size() || y >= clip.max().y)
      break;
    i = stop + 1;
  }
  if (active) {
    float x = ox + l.x(caret), y = oy + l.y(caret);
    if (anchor == caret &&
        (theme.reduceMotion || std::fmod(ui.time - store->GetFloat(timeKey), 1.) < .5))
      ui.fill({std::round(x), y, 1, line}, theme.accent);
    auto &ime = ImGui::GetCurrentContext()->PlatformImeData;
    ime.WantVisible = ime.WantTextInput = true;
    ime.InputPos = {x, y};
    ime.InputLineHeight = line;
    ime.ViewportId = ImGui::GetWindowViewport()->ID;
  }
  ui.draw->PopClipRect();
  store->SetInt(cursorKey, int(caret));
  store->SetInt(anchorKey, int(anchor));
  store->SetBool(activeKey, active);
  store->SetFloat(columnKey, preferredX);
  store->SetFloat(sxKey, sx);
  store->SetFloat(syKey, sy);
  if (!secure)
    ui.semantics.back().value = value;
  return changed;
}
} // namespace MacUI
