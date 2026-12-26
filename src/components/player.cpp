#include <macui/player.hpp>
#include "popup.hpp"
#include "thumb.hpp"
#include "traffic.hpp"
#include "player_icons.hpp"
#include "field_tracks.hpp"
#include <cmath>
#include <cstdio>

namespace MacUI {
void Player::seek(double seconds) {
  position = std::clamp(seconds, 0., std::max(0., duration));
  idle = 0;
}
void Player::togglePlayback() {
  if (duration <= 0 || closed)
    return;
  if (!playing && position >= duration)
    seek(0);
  playing = !playing;
  poster = false;
  idle = 0;
}
void Player::advance(double elapsed) {
  if (closed || !playing || scrubbing || elapsed <= 0)
    return;
  position += elapsed * rate;
  if (position >= duration) {
    if (loop && duration > 0)
      position = std::fmod(position, duration);
    else {
      position = std::max(0., duration);
      playing = false;
      idle = 0;
    }
  }
}

namespace {
std::string timestamp(double value, bool hours) {
  int t = int(std::clamp(value, 0., 2147483647.));
  char out[32];
  if (hours)
    std::snprintf(out, sizeof out, "%d:%02d:%02d", t / 3600, t / 60 % 60, t % 60);
  else
    std::snprintf(out, sizeof out, "%02d:%02d", t / 60, t % 60);
  return out;
}

struct Overlay {
  Context &u;
  Player &p;
  float opacity;
  bool desktop;
  Rect video;
  Color white(float factor = 1) const {
    return rgb(0xffffff,
               unsigned(std::round(255 * factor * opacity * (u.disabled ? .48f : 1.f))));
  }
  Color utilityInk() const { return white(u.theme.contrast ? 1.f : .60f); }
  Color transportInk() const { return white(desktop && !u.theme.contrast ? .949f : 1.f); }
  bool cinema() const { return p.style == PlayerStyle::Cinema; }
  void surface(Rect r, float press = 0, bool transport = false) {
    if (u.glassCallback && !u.theme.opaque) {
      Glass g{r.x, r.y, r.w, r.h, r.h * .5f};
      g.media = g.capsule = true;
      if (desktop)
        g.mediaTone = transport ? Glass::MediaTone::Transport : Glass::MediaTone::Panel;
      g.press = press;
      g.tint[3] = opacity;
      g.rim = cinema() ? 1.f : press;
      g.shadow *= opacity * (cinema() ? 1.f : press);
      g.lens = r.h / 2;
      u.glass(g);
    } else {
      u.fill(r, rgb(press > 0 ? 0x656569 : 0x303035, unsigned(opacity * 255)), r.h / 2);
    }
    if (u.theme.contrast)
      u.outline(r, white(), r.h / 2);
  }
  float feedback(const Hit &h) {
    if (h.over || h.down || h.clicked)
      p.idle = 0;
    return std::clamp(u.animate(h.id, h.down ? 1.f : h.over ? .42f : 0.f, 28, .85f),
                      0.f, 1.f);
  }
  Hit control(const char *key, const char *label, Rect r, bool group = false,
              bool utility = false) {
    auto h = u.hit(key, r, "button", label);
    float press = feedback(h);
    if (group || press > .004f)
      surface(r, press, group && !utility);
    return h;
  }
  // The hit cells tile the entire pill. The circular hover and glyph share
  // the center of the corresponding end cap, independent of the cell width.
  template <class Icon>
  bool panelButton(const char *key, const char *label, Rect cell, bool trailing, Icon icon) {
    auto h = u.hit(key, cell, "button", label);
    float press = feedback(h);
    float radius = cell.h * .5f;
    float x = trailing ? cell.max().x - radius : cell.x + radius;
    float y = cell.y + radius;
    // Native black-frame hover lifts the panel from 80 to 98. Lighten
    // the existing glass without drawing a second lens, rim or shadow.
    float hover = press / .42f;
    if (hover > .004f)
      u.draw->AddCircleFilled({x, y}, radius, white(hover * (18.f / 175.f)), 48);
    float ink = u.theme.contrast ? 1.f : std::lerp(.60f, .95f, std::min(1.f, hover));
    icon(u.draw, x, y, white(ink));
    return h.clicked;
  }
  void play(float x, float y, float size, bool poster) {
    Rect r{x - size / 2, y - size / 2, size, size};
    if (control("play", p.playing ? "Pause" : "Play", r, poster).clicked)
      p.togglePlayback();
    if (p.playing) {
      float k = cinema() ? size / (desktop ? 36.f : 32.f) : 1.f;
      for (float a : {-5.f, 1.f})
        u.fill({x + k * a, y - 6 * k, 4 * k, 13 * k}, transportInk(), k);
    } else {
      if (cinema()) {
        // Rounded triangle with the optical center shifted toward the tip.
        auto d = u.draw;
        if (desktop) {
          d->PathArcTo({x - 11.5f, y - 16.3f}, 3.5f, 3.14159f, 5.236f, 10);
          d->PathArcTo({x + 17, y}, 3.1f, -1.0472f, 1.0472f, 10);
          d->PathArcTo({x - 11.5f, y + 16.3f}, 3.5f, 1.0472f, 3.14159f, 10);
          d->PathFillConvex(transportInk());
          return;
        }
        const float k = size / 64.f;
        d->PathArcTo({x - 9 * k, y - 12 * k}, 3 * k, 3.14159f, 5.236f, 10);
        d->PathArcTo({x + 12 * k, y}, 3 * k, -1.0472f, 1.0472f, 10);
        d->PathArcTo({x - 9 * k, y + 12 * k}, 3 * k, 1.0472f, 3.14159f, 10);
        d->PathFillConvex(white());
        return;
      }
      float k = poster ? size / 60.f : .56f;
      if (poster)
        x += k;
      else {
        x -= .5f;
        y += .5f;
      }
      auto d = u.draw;
      d->PathLineTo({x - 7 * k, y - 11 * k});
      d->PathLineTo({x + 12 * k, y - k});
      d->PathLineTo({x + 12 * k, y + k});
      d->PathLineTo({x - 7 * k, y + 11 * k});
      d->PathLineTo({x - 8 * k, y + 10 * k});
      d->PathLineTo({x - 8 * k, y - 10 * k});
      d->PathFillConvex(white());
    }
  }
  void skip(float x, float y, int dir) {
    if (control(dir < 0 ? "back" : "forward",
                dir < 0 ? "Back 15 seconds" : "Forward 15 seconds", {x - 14, y - 14, 28, 28})
            .clicked)
      p.seek(p.position + 15 * dir);
    auto d = u.draw;
    d->PathArcTo({x + .5f, y + 1}, 5.9f, dir < 0 ? -1.45f : -1.03f, dir < 0 ? 4.15f : 4.58f,
                 26);
    d->PathStroke(white(), 1.3f);
    d->AddTriangleFilled({x + dir * 3, y - 5}, {x - dir * 1, y - 7.6f}, {x - dir * 1, y - 2.4f},
                         white());
    u.text({x - 7, y - 5, 15, 12}, "15", 7, white(), true);
  }
  void skipTen(float x, float y, int dir, float size = 48) {
    if (control(dir < 0 ? "back" : "forward",
                dir < 0 ? "Back 10 seconds" : "Forward 10 seconds", {x - size / 2, y - size / 2, size, size},
                true)
            .clicked)
      p.seek(p.position + 10 * dir);
    auto d = u.draw;
    if (desktop) {
      const auto c = transportInk();
      x += .3f;
      d->PathArcTo({x, y}, 13.05f, dir < 0 ? -1.46f : -1.02f,
                   dir < 0 ? 4.16f : 4.60f, 56);
      d->PathStroke(c, 2.35f);
      // Rounded arrowhead, with the point tangent to the top of the ring.
      float left = dir < 0 ? 1.f : -1.f;
      auto pt = [&](float dx, float dy) { return ImVec2{x + left * dx, y - 13 + left * dy}; };
      d->PathLineTo(pt(1.6f, -4));
      d->PathLineTo(pt(2.5f, -3.8f));
      d->PathLineTo(pt(2.5f, 3.7f));
      d->PathLineTo(pt(1.6f, 4));
      d->PathLineTo(pt(-3.4f, .6f));
      d->PathLineTo(pt(-3.4f, -.6f));
      d->PathFillConvex(c);
      // Draw the numerals as centerlines to avoid font-dependent alignment.
      d->PathLineTo({x - 6.9f, y - 3});
      d->PathLineTo({x - 4.3f, y - 5});
      d->PathLineTo({x - 4.3f, y + 5.4f});
      d->PathStroke(c, 1.9f);
      d->PathEllipticalArcTo({x + 3.1f, y}, {3.15f, 4.65f}, 0, 0, 6.283185f * 31 / 32, 31);
      d->PathStroke(c, 1.9f, ImDrawFlags_Closed);
      return;
    }
    d->PathArcTo({x, y + 1}, 12, dir < 0 ? -1.5f : -1.08f, dir < 0 ? 4.22f : 4.64f, 40);
    d->PathStroke(white(), 2.3f);
    d->AddTriangleFilled({x + dir * 5, y - 11}, {x - dir * 2, y - 16}, {x - dir * 2, y - 6},
                         white());
    u.text({x - 10, y - 8, 20, 18}, "10", 12, white(), true);
  }
  void fullscreen(Rect bounds) {
    if (!p.allowExpand)
      return;
    auto action = control("expand", p.expanded ? "Exit full screen" : "Full screen",
                          bounds, true, true);
    if (action.clicked) {
      p.mini = false;
      p.expanded = !p.expanded;
    }
    detail::player::fullscreen(u.draw, bounds.x + bounds.w / 2, bounds.y + bounds.h / 2,
                               p.expanded, utilityInk());
  }
  void panel(Rect r, bool &overPanel) {
    if (ImGui::IsMouseHoveringRect(r.min(), r.max())) {
      overPanel = true;
      p.idle = 0;
    }
    surface(r);
  }
  void tracks(TrackKind kind, Rect button) {
    const bool captions = kind == TrackKind::Subtitles;
    const char *key = captions ? "captions" : "audio";
    bool opening = panelButton(key, captions ? "Subtitles" : "Audio options", button,
                               !captions, captions ? detail::player::subtitles : detail::player::audio);
    if (opening)
      ImGui::OpenPopup(key);
    if (!ImGui::IsPopupOpen(key))
      return;
    p.idle = 0;
    detail::FieldTracks fallback(p);
    auto owner = p.trackProvider;
    TrackProvider &provider = owner ? *owner : fallback;
    auto menu = provider.menu(kind);
    if (menu.title.empty())
      menu.title = captions ? "Subtitles" : "Audio";
    if (menu.options.empty()) {
      if (menu.emptyLabel.empty())
        menu.emptyLabel = captions ? "No subtitles available" : "No audio available";
      menu.options.push_back({{}, menu.emptyLabel, false});
    }
    const int rows = int(menu.options.size());
    // Both native menus meet the bottom-right corner of the video. Reserve
    // one row for the scroll indicator when more tracks are available.
    auto viewport = ImGui::GetMainViewport();
    auto end = video.max();
    float right = std::min(end.x, viewport->WorkPos.x + viewport->WorkSize.x) - 4;
    float bottom = std::min(end.y, viewport->WorkPos.y + viewport->WorkSize.y) - 4;
    float room = bottom - std::max(video.y, viewport->WorkPos.y) - 4;
    float width = std::min(captions ? 192.f : 213.f, right - viewport->WorkPos.x - 4);
    constexpr float inset = 5, rowHeight = 24, header = inset + rowHeight;
    // A short menu ends with the same inset as the sides. Scrolling menus
    // instead reserve the measured 25 pt footer for the downward chevron.
    constexpr float scrollFooter = 25;
    const int maxRows = captions ? 10 : 6;
    bool scrollable = rows > maxRows || header + rows * rowHeight + inset > room;
    float footer = scrollable ? scrollFooter : inset;
    if (width < 60 || room < header + rowHeight + footer)
      return;
    int capacity = std::min(maxRows, int((room - header - footer) / rowHeight));
    int visible = std::min(rows, capacity);
    int limit = rows - visible;
    float height = header + visible * rowHeight + footer;
    Rect bounds{right - width, bottom - height, width, height};
    detail::Popup popup{u, key, bounds, height, opening, 13, 0, true};
    if (!popup)
      return;
    bounds = popup.bounds;
    auto store = ImGui::GetStateStorage();
    auto scroll = ImGui::GetID("track-scroll");
    int first = opening ? 0 : store->GetInt(scroll);
    // The popup covers the triggering button. Wait for pointer movement
    // before highlighting a row underneath the opening click.
    auto moved = ImGui::GetID("track-moved");
    if (opening)
      store->SetBool(moved, false);
    else if (ImGui::GetIO().MouseDelta.x || ImGui::GetIO().MouseDelta.y ||
             ImGui::IsMouseClicked(0) || ImGui::GetIO().MouseWheel)
      store->SetBool(moved, true);
    if (!u.disabled && ImGui::IsWindowHovered()) {
      float wheel = ImGui::GetIO().MouseWheel;
      if (wheel)
        first -= int(std::copysign(std::ceil(std::abs(wheel)), wheel));
    }
    if (!u.disabled) {
      if (ImGui::IsKeyPressed(ImGuiKey_PageDown))
        first += visible;
      if (ImGui::IsKeyPressed(ImGuiKey_PageUp))
        first -= visible;
    }
    first = std::clamp(first, 0, limit);
    u.text({bounds.x + 16, bounds.y + inset, width - 38, rowHeight}, menu.title, 13,
           rgb(u.theme.contrast ? 0xbbbbbb : 0x606060));
    auto arrow = [&](int step, float cy) {
      float cx = bounds.x + width * .5f;
      auto h = u.hit(step < 0 ? "Previous tracks" : "More tracks",
                     {cx - 12, cy - 10, 24, 20});
      u.draw->PathLineTo({cx - 4, cy - 2 * step});
      u.draw->PathLineTo({cx, cy + 2 * step});
      u.draw->PathLineTo({cx + 4, cy - 2 * step});
      u.draw->PathStroke(white(h.over ? 1.f : .65f), 1.4f);
      if (h.clicked)
        first += step;
    };
    if (first > 0)
      arrow(-1, bounds.y + 15);
    if (first < limit)
      arrow(1, bounds.max().y - 12);
    store->SetInt(scroll, first);
    for (int i = first; i < first + visible; ++i) {
      const auto &option = menu.options[i];
      // Use the provider's ID for input ownership, never the translated text
      // or the current list position. A provider can reorder rows mid-click.
      ImGui::PushID(option.id.c_str());
      Rect row{bounds.x + inset, bounds.y + header + (i - first) * rowHeight,
               width - 2 * inset, rowHeight};
      bool disabled = u.disabled;
      u.disabled |= !option.enabled || option.id.empty();
      auto h = u.hit("track", row, "menuitem", option.label.c_str());
      bool hover = (h.over && store->GetBool(moved)) ||
                   (h.focus && ImGui::GetIO().NavVisible);
      if (hover)
        u.fill(row, detail::mixColor(rgb(0x111111), u.theme.accent, .73f), 7);
      auto ink = white(hover || u.theme.contrast ? 1.f : .86f);
      if (!option.id.empty() && option.id == menu.selectedId) {
        u.semantics.back().value = "checked";
        u.draw->PathLineTo({row.x + 13, row.y + 12});
        u.draw->PathLineTo({row.x + 16.5f, row.y + 16});
        u.draw->PathLineTo({row.x + 22, row.y + 8});
        u.draw->PathStroke(ink, 1.7f);
      }
      u.text({row.x + 26, row.y, row.w - 30, rowHeight}, option.label, 13, ink);
      u.disabled = disabled;
      ImGui::PopID();
      if (h.clicked && provider.select(kind, option.id))
        ImGui::CloseCurrentPopup();
    }
  }
  void shareMenu(Rect button) {
    bool opening = panelButton("share", "Share", button, true, detail::player::share);
    if (opening)
      ImGui::OpenPopup("share");
    if (!ImGui::IsPopupOpen("share"))
      return;
    auto bounds = detail::dropdown(detail::popupArea(), button, {184, 70});
    detail::Popup popup{u, "share", bounds, 70, opening, 16};
    if (!popup)
      return;
    float top = popup.top + 7;
    if (item(popup.bounds, top, "Copy title", false, !p.title.empty()))
      ImGui::SetClipboardText(p.title.c_str());
    if (item(popup.bounds, top, "Copy playback time", false))
      ImGui::SetClipboardText(timestamp(p.position, p.duration >= 3600).c_str());
  }
  void playbackMenu() {
    bool opening = !u.disabled && ImGui::IsWindowHovered() && ImGui::IsMouseClicked(1) &&
                   ImGui::IsMouseHoveringRect(video.min(), video.max());
    if (opening)
      ImGui::OpenPopup("playback");
    if (!ImGui::IsPopupOpen("playback"))
      return;
    p.idle = 0;
    auto storage = ImGui::GetStateStorage();
    auto id = ImGui::GetID("playback-origin");
    if (opening) {
      storage->SetFloat(id, ImGui::GetMousePos().x);
      storage->SetFloat(id + 1, ImGui::GetMousePos().y);
    }
    ImVec2 origin{storage->GetFloat(id), storage->GetFloat(id + 1)};
    auto bounds = detail::atPointer(detail::popupArea(), origin, {184, 182});
    detail::Popup popup{u, "playback", bounds, 182, opening, 13, 0, true};
    if (popup) {
      float top = popup.top + 7;
      rates(popup.bounds, top);
    }
  }
  void tvHeader(Rect r, bool &overPanel) {
    if (!p.expanded || ImGui::IsMouseHoveringRect(r.min(), {r.x + 86, r.y + 32})) {
      switch (detail::traffic(u, {r.x + 16, r.y + 16}, p.expanded, opacity, p.allowExpand)) {
      case WindowAction::Close:
        p.playing = p.expanded = false;
        p.closed = true;
        break;
      case WindowAction::Minimize:
        p.expanded = false;
        p.mini = true;
        break;
      case WindowAction::Restore:
        p.expanded = false;
        break;
      case WindowAction::Zoom:
        p.expanded = true;
        break;
      default:
        break;
      }
    }
    const float y = r.y + 49;
    Rect group{r.x + 40, y - 17, 69, 34};
    panel(group, overPanel);
    if (panelButton("mini", "Picture in picture", {group.x, group.y, 35, 34}, false,
                    detail::player::pictureInPicture)) {
      p.mini = true;
      p.expanded = false;
    }
    shareMenu({group.x + 35, group.y, 34, 34});
    fullscreen({group.max().x + 8, group.y, 34, 34});
    if (!p.showVolume)
      return;
    Rect volume{r.max().x - 189, y - 17, 149, 34};
    panel(volume, overPanel);
    slider({volume.x + 13, y - 2, 92.5f, 4}, true);
    if (panelButton("mute", p.muted ? "Unmute" : "Mute", {volume.max().x - 34, y - 17, 34, 34},
                    true, [&](ImDrawList *draw, float cx, float cy, Color ink) {
                      detail::player::speaker(draw, cx, cy, p.muted ? 0 : p.volume, ink);
                    }))
      toggleMute();
  }
  void tvFooter(Rect r, bool &overPanel) {
    const float left = r.x + 40, right = r.max().x - 40, y = r.max().y - 40;
    Rect group{right - 81, y - 54, 81, 36};
    panel(group, overPanel);
    tracks(TrackKind::Subtitles, {group.x, group.y, 41, 36});
    tracks(TrackKind::Audio, {group.x + 41, group.y, 40, 36});
    float width = group.x - left - 12;
    u.text({left, y - 65, width, 21}, p.subtitle, 15, white(216.f / 255));
    if (p.titleFont)
      ImGui::PushFont(p.titleFont, 26);
    u.text({left, y - 46, width, 32}, p.title, 26, white(216.f / 255));
    if (p.titleFont)
      ImGui::PopFont();
    const bool hours = p.duration >= 3600;
    auto time = [&](double t) {
      auto str = timestamp(t, hours);
      if (!hours && str[0] == '0')
        str.erase(0, 1);
      return str;
    };
    const float pad = hours ? 76 : 56;
    slider({left + pad, y - 3, right - left - 2 * pad, 6}, false);
    u.text({left + 2, y - 10, pad - 12, 22}, time(p.position), 13, white(216.f / 255));
    u.text({right - pad + 7, y - 10, pad - 5, 22}, "−" + time(std::ceil(p.duration - p.position)),
           13, white(216.f / 255), true);
  }
  void tvControls(Rect r, bool &overPanel) {
    tvHeader(r, overPanel);
    // The odd-sized desktop window rounds horizontal and vertical centers oppositely.
    const float x = r.x + std::ceil(r.w / 2), y = r.y + std::floor(r.h / 2);
    skipTen(x - 144, y, -1, 64);
    skipTen(x + 144, y, 1, 64);
    play(x, y, 96, true);
    tvFooter(r, overPanel);
    playbackMenu();
  }
  void miniControls(Rect r, bool &overPanel) {
    float x = r.x + r.w / 2, y = r.y + r.h / 2;
    bool tall = r.h >= 152;
    if (tall) {
      float top = r.y + 25;
      if (control("close", "Close player", {r.x + 8, r.y + 8, 34, 34}, true).clicked) {
        p.playing = p.expanded = p.mini = false;
        p.closed = true;
      }
      for (float sign : {-1.f, 1.f})
        u.draw->AddLine({r.x + 19, top + 6 * sign}, {r.x + 31, top - 6 * sign}, white(), 1.7f);
      float pip = r.max().x - 25;
      fullscreen({pip - 59, top - 17, 34, 34});
      if (control("mini", p.mini ? "Restore player" : "Picture in picture",
                  {pip - 17, top - 17, 34, 34}, true)
              .clicked) {
        p.mini = !p.mini;
        p.expanded = false;
      }
      u.outline({pip - 10, top - 8, 16, 12}, white(), 2, 1.4f);
      u.fill({pip - 3, top - 2, 14, 11}, white(), 2);
    } else {
      y -= 19;
    }
    if (r.w >= 208) {
      skipTen(x - 76, y, -1);
      skipTen(x + 76, y, 1);
    }
    play(x, y, tall ? 64 : 48, true);
    Rect bar{r.x + 8, r.max().y - 42, r.w - 16, 34};
    overPanel = ImGui::IsMouseHoveringRect(bar.min(), bar.max());
    if (overPanel)
      p.idle = 0;
    surface(bar);
    bool hours = p.duration >= 3600;
    float pad = hours ? 64 : 47;
    auto label = [&](float left, double seconds, bool remaining) {
      auto str = timestamp(seconds, hours);
      if (!hours && str[0] == '0')
        str.erase(0, 1);
      u.text({left, bar.y, pad, 34}, (remaining ? "-" : "") + str, 11,
             white(u.theme.contrast ? 1.f : .64f), true);
    };
    label(bar.x + 2, p.position, false);
    label(bar.max().x - pad - 4, p.duration - p.position, true);
    slider({bar.x + pad, bar.y + 13, bar.w - 2 * pad - 7, 8}, false);
  }
  void slider(Rect track, bool volume) {
    const char *id = volume ? "Volume" : "Timeline";
    const float grab = desktop ? (volume ? 6 : 10) : 0;
    Rect hit{track.x - grab, track.y + track.h / 2 - 14, track.w + 2 * grab, 28};
    auto h = u.hit(id, hit, "slider", id);
    const bool drag = h.down && ImGui::IsMouseDown(0) && !u.disabled;
    if (!volume)
      p.scrubbing = drag;
    if (h.over || h.down)
      p.idle = 0;
    float a = detail::lift(u, id, h, Thumb::Slider);
    float value = std::clamp(volume ? (p.muted ? 0 : p.volume) : float(p.position / p.duration),
                             0.f, 1.f);
    float delta = 0;
    if (h.focus && !u.disabled && ImGui::GetIO().NavVisible)
      delta = float(ImGui::IsKeyPressed(ImGuiKey_RightArrow)) -
              float(ImGui::IsKeyPressed(ImGuiKey_LeftArrow));
    // The TV rail contains the scrubber even at zero. Its guide and the
    // photographed 0:07 position both fit a half-thumb endpoint inset.
    const float inset = desktop && !volume ? 10 : cinema() ? 0 : 8;
    float length = track.w - 2 * inset;
    const bool release = !u.disabled && ImGui::IsItemDeactivated() && ImGui::IsMouseReleased(0);
    if (drag || release || delta) {
      value = std::clamp((drag || release)
                             ? (ImGui::GetIO().MousePos.x - track.x - inset) / length
                             : value + delta * (volume ? .05f : float(5 / p.duration)),
                         0.f, 1.f);
      if (volume) {
        p.muted = false;
        p.volume = value;
      } else
        p.seek(value * p.duration);
    }
    u.semantics.back().value = std::to_string(std::lround(value * 100));
    if (desktop) {
      const float center = track.x + inset + value * length;
      // On black: panel 80, filled volume rail 195, inactive timeline 25.
      Color ink = white(volume && !u.theme.contrast ? 168.f / 255 : 1.f);
      float end = track.x + detail::fillLength(track.w, center - track.x, value);
      if (value < 1)
        u.fill({end, track.y, track.max().x - end, track.h},
               white(u.theme.contrast ? .4f : volume ? .2f : 25.f / 255), track.h / 2);
      const float fill = detail::fillSlider(u, track, center, value, ink);
      float w = volume ? 11 : 20, height = volume ? 11 : 16;
      const float cy = track.y + track.h / 2 - (volume ? .5f : 0);
      Rect thumb{center - w / 2, cy - height / 2, w, height};
      if (volume && !a && !u.theme.contrast) {
        // An inscribed circle avoids the square shoulders of a tiny rounded rect.
        if (!u.theme.opaque) {
          u.draw->AddCircleFilled({center, cy}, 6.5f, rgb(0, unsigned(17 * opacity)), 32);
          u.draw->AddCircleFilled({center, cy + 1}, 5.8f, rgb(0, unsigned(25 * opacity)), 32);
        }
        u.draw->AddCircleFilled({center, cy}, 5.5f, rgb(0xa8a8a8, unsigned(opacity * 255)), 32);
        return;
      }
      if (!u.theme.opaque) {
        auto shadow = thumb;
        shadow.y += 1;
        u.fill(shadow.inset(-1), rgb(0, unsigned(19 * opacity * (1 - a))), height / 2 + 1);
        u.fill(shadow, rgb(0, unsigned(26 * opacity * (1 - a))), height / 2);
      }
      Color rest = volume && !u.theme.contrast ? rgb(0xa8a8a8, unsigned(opacity * 255)) : white();
      detail::drawThumb(u, Thumb::Slider, thumb.inset(-2 * a), rest, a, center, track, fill, ink);
      return;
    }
    float center = std::floor(track.x + length * value) + 8.5f;
    u.fill(track, white(cinema() ? .22f : .102f), 4);
    if (cinema()) {
      center = track.x + length * value;
      if (!a && !(h.focus && ImGui::GetIO().NavVisible) && !h.over && !u.theme.contrast) {
        detail::fillSlider(u, track, center, value, white());
        return;
      }
    }
    Rect thumb{center - 10.5f, track.y - 5, 21, 17};
    if (!u.theme.opaque)
      for (int i = 3; i > 0; --i)
        u.fill({thumb.x - i, thumb.y + 2 - i, 21.f + 2 * i, 17.f + 2 * i},
               rgb(0, unsigned((i == 1   ? 12
                                : i == 2 ? 5
                                         : 2) *
                               opacity * (1 - a))),
               9 + i);
    const float fill = detail::fillSlider(u, track, center, value, white());
    detail::drawThumb(u, Thumb::Slider, thumb.inset(-2 * a), white(), a, center, track, fill,
                      white());
  }
  void toggleMute() {
    p.muted = !p.muted;
    if (!p.muted && p.volume == 0)
      p.volume = 1;
  }
  void speaker(Rect r) {
    surface(r);
    const float x = r.max().x - 18, y = r.y + 23;
    if (r.w > 80)
      slider({r.x + 8, y - 4, r.w - 40, 8}, true);
    if (control("mute", p.muted ? "Unmute" : "Mute", {x - 14, y - 14, 28, 28}).clicked)
      toggleMute();
    auto d = u.draw;
    u.fill({x - 8, y - 2.5f, 5, 6}, white(), 1);
    d->AddQuadFilled({x - 5, y - 2}, {x, y - 5.5f}, {x, y + 6}, {x - 5, y + 3}, white());
    if (p.muted || !p.volume)
      d->AddLine({x - 7, y - 7}, {x + 6, y + 6}, white(), 1.7f);
    else
      for (int i = 0; i < 2; ++i) {
        d->PathArcTo({x, y + .5f}, 3.9f + 3 * i, -.64f, .64f, 12);
        d->PathStroke(white(p.volume > (i + 1) / 3.f ? 1 : .55f), 1.4f);
      }
  }
  void expand(Rect r) {
    if (control("expand", p.expanded ? "Exit full screen" : "Full screen", r, true).clicked)
      p.expanded = !p.expanded;
    for (float s : {-1.f, 1.f}) {
      float x = r.x + r.w / 2, y = r.y + r.h / 2;
      float outer = p.expanded ? 1 : 7, inner = p.expanded ? 6 : 2;
      auto point = [&](float a, float b) { return ImVec2{x + s * a, y + s * b}; };
      u.draw->AddLine(point(1, 1), point(7, 7), white(), 1.6f);
      u.draw->PathLineTo(point(inner, outer));
      u.draw->PathLineTo(point(outer, outer));
      u.draw->PathLineTo(point(outer, inner));
      u.draw->PathStroke(white(), 1.6f);
    }
  }
  void more(float x, float y) {
    Rect r{x - 14, y - 14, 28, 28};
    bool opening = control("more", "Playback options", r).clicked;
    for (int a : {-7, 0}) {
      u.draw->PathLineTo({x + a + .5f, y - 6});
      u.draw->PathLineTo({x + a + 6, y + .5f});
      u.draw->PathLineTo({x + a + .5f, y + 7});
      u.draw->PathStroke(white(), 1.7f);
    }
    if (opening)
      ImGui::OpenPopup("options");
    if (!ImGui::IsPopupOpen("options"))
      return;
    p.idle = 0;
    auto panel = detail::dropdown(detail::popupArea(), r, {174, 210});
    detail::Popup popup{u, "options", panel, 210, opening, 16};
    if (!popup)
      return;
    float top = popup.top + 7;
    rates(popup.bounds, top);
    if (item(popup.bounds, top, "Remaining time", p.remaining))
      p.remaining = !p.remaining;
  }
  bool item(Rect bounds, float &top, const char *label, bool checked, bool enabled = true) {
    Rect row{bounds.x + 6, top, bounds.w - 12, 28};
    bool disabled = u.disabled;
    u.disabled |= !enabled;
    auto h = u.hit(label, row, "menuitem");
    if (h.over)
      u.fill(row, rgb(0xffffff, 40), 7);
    if (checked) {
      float left = row.x + 7;
      u.draw->PathLineTo({left, top + 14});
      u.draw->PathLineTo({left + 3, top + 17});
      u.draw->PathLineTo({left + 9, top + 10});
      u.draw->PathStroke(white(), 1.6f);
    }
    u.text({row.x + 23, top, row.w - 24, 28}, label, 13, white());
    u.disabled = disabled;
    top += 28;
    if (h.clicked)
      ImGui::CloseCurrentPopup();
    return h.clicked;
  }
  void rates(Rect bounds, float &top) {
    for (auto [speed, label] : {std::pair{.5f, "0.5×"},
                                {1.f, "Normal speed"},
                                {1.25f, "1.25×"},
                                {1.5f, "1.5×"},
                                {2.f, "2×"}})
      if (item(bounds, top, label, p.rate == speed))
        p.rate = speed;
    if (item(bounds, top, "Loop", p.loop))
      p.loop = !p.loop;
  }
};
} // namespace

void videoControls(Context &u, const char *id, Rect r, Player &p, bool shortcuts) {
  if (p.closed || r.w <= 0 || r.h <= 0 || !(p.duration > 0)) {
    p.scrubbing = false;
    return;
  }
  ImGui::PushID(id);
  ImGui::PushClipRect(r.min(), r.max(), true);
  bool dark = u.theme.dark;
  const bool cinema = p.style == PlayerStyle::Cinema;
  const int step = cinema ? 10 : 15;
  u.theme.dark = true;
  auto &io = ImGui::GetIO();
  bool inside = ImGui::IsMouseHoveringRect(r.min(), r.max()) && ImGui::IsWindowHovered();
  bool popup = ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup);
  if (shortcuts && !u.disabled && !popup && !io.WantTextInput && !io.KeyMods) {
    if (ImGui::IsKeyPressed(ImGuiKey_Escape))
      p.expanded = false;
    if (p.allowExpand && ImGui::IsKeyPressed(ImGuiKey_F, false)) {
      p.mini = false;
      p.expanded = !p.expanded;
    }
    if (p.showVolume && ImGui::IsKeyPressed(ImGuiKey_M, false)) {
      p.muted = !p.muted;
      if (!p.muted && p.volume == 0)
        p.volume = 1;
      p.idle = 0;
    }
    if (!io.NavVisible) {
      if (ImGui::IsKeyPressed(ImGuiKey_Space, false))
        p.togglePlayback();
      if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow))
        p.seek(p.position - step);
      if (ImGui::IsKeyPressed(ImGuiKey_RightArrow))
        p.seek(p.position + step);
    }
  }
  if (!p.playing || p.scrubbing || popup || io.NavVisible ||
      (inside && ImGui::IsMouseClicked(1)) ||
      (inside && (io.MouseDelta.x || io.MouseDelta.y || ImGui::IsMouseClicked(0))))
    p.idle = 0;
  else
    p.idle += u.delta;
  float opacity =
      std::clamp(u.animate(ImGui::GetID("visibility"), p.idle < 3, 24, 1), 0.f, 1.f);
  p.scrubbing = false;
  bool overPanel = false;
  const bool desktop = cinema && !p.mini && r.w >= 384 && r.h >= 300;
  std::string providerCue;
  auto provider = p.trackProvider;
  if (provider && r.h >= 160)
    providerCue = provider->captionAt(p.position);
  const auto &cue = provider ? providerCue : p.caption;
  bool captions = provider || (p.captionsEnabled && (p.hasCaptions || !p.subtitleTracks.empty()));
  if (captions && !cue.empty() && r.h >= 160) {
    float y = r.max().y - 52 - (desktop ? 94 : 46) * opacity;
    float width = std::min(r.w, ImGui::GetFont()->CalcTextSizeA(17, 1e6, 0, cue.c_str()).x + 22);
    Rect box{r.x + (r.w - width) / 2, y, width, 30};
    u.fill(box, rgb(0, 190), 5);
    u.text(box, cue, 17, rgb(0xffffff), true);
  }
  if (opacity > .003f) {
    Overlay hud{u, p, opacity, desktop, r};
    if (desktop) {
      auto shade = [&](float top, float bottom, int a, int b) {
        auto first = rgb(0, unsigned(a * opacity)), last = rgb(0, unsigned(b * opacity));
        u.draw->AddRectFilledMultiColor({r.x, top}, {r.max().x, bottom}, first, first, last, last);
      };
      shade(r.y, r.y + r.h * .32f, 122, 0);
      shade(r.y + r.h * .56f, r.max().y, 0, 177);
    } else if (!u.theme.opaque)
      u.fill(r, rgb(0, unsigned(102 * opacity)));
    if ((!cinema && p.poster && !p.playing) || r.w < 186 || r.h < (cinema ? 100 : 62))
      hud.play(r.x + r.w / 2, r.y + r.h / 2, std::min({60.f, r.w, r.h}), true);
    else if (desktop)
      hud.tvControls(r, overPanel);
    else if (cinema)
      hud.miniControls(r, overPanel);
    else {
      if (r.h >= 112) {
        if (p.allowExpand)
          hud.expand({r.x + 6, r.y + 6, 47, 46});
        if (p.showVolume) {
          float width = r.w >= 240 ? 174 : 46;
          Rect volume{r.max().x - width - 6, r.y + 6, width, 46};
          overPanel = ImGui::IsMouseHoveringRect(volume.min(), volume.max());
          hud.speaker(volume);
        }
      }
      // WebKit probe, 320/480/640/856/1280 pt widths.
      float width = std::min(750.f, r.w - 12), y = r.max().y - 29;
      Rect bar{r.x + std::floor((r.w - width) / 2), y - 23, width, 46};
      overPanel |= ImGui::IsMouseHoveringRect(bar.min(), bar.max());
      if (overPanel && inside)
        p.idle = 0;
      hud.surface(bar);
      bool wide = width >= 750, skip = width >= 400, hours = p.duration >= 3600;
      float x = bar.x + (skip ? 56 : 27);
      if (skip) {
        hud.skip(x - 28, y, -1);
        hud.skip(x + 28, y, 1);
      }
      hud.play(x, y, 28, false);
      float extra = hours ? 14 : 0;
      bool times = width >= 260;
      float left = bar.x + (wide ? 176 : skip ? 146 : times ? 88 : 48) + (times ? extra : 0);
      float right = bar.max().x - (wide ? 122 : times ? 93 : 50) - (times ? extra : 0);
      if (times) {
        float pad = (wide ? 27 : 22) + extra / 2;
        float w = 44 + extra;
        auto label = [&](float cx, const std::string &s) {
          u.text({cx - w / 2, y - 11, w, 22}, s, 12.5f, hud.white(), true);
        };
        label(left - pad, timestamp(p.position, hours));
        label(right + pad,
              (p.remaining ? "-" : "") +
                  timestamp(p.remaining ? p.duration - p.position : p.duration, hours));
      }
      hud.slider({left, y - 4, right - left, 8}, false);
      hud.more(bar.max().x - 30, y);
    }
  }
  // Register the video last so it never steals a drag from the controls.
  if (u.hit("picture", r, "video", "Video").clicked && (!overPanel || io.NavVisible))
    p.togglePlayback();
  u.theme.dark = dark;
  ImGui::PopClipRect();
  ImGui::PopID();
}
} // namespace MacUI
