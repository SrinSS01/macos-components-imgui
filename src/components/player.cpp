#include <macui/player.hpp>
#include "popup.hpp"
#include "thumb.hpp"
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
  Color white(float factor = 1) const {
    return rgb(0xffffff,
               unsigned(std::round(255 * factor * opacity * (u.disabled ? .48f : 1.f))));
  }
  bool cinema() const { return p.style == PlayerStyle::Cinema; }
  void surface(Rect r, float press = 0) {
    if (u.glassCallback && !u.theme.opaque) {
      Glass g{r.x, r.y, r.w, r.h, r.h * .5f};
      g.media = g.capsule = true;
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
  Hit control(const char *key, const char *label, Rect r, bool group = false) {
    auto h = u.hit(key, r, "button", label);
    float press = std::clamp(u.animate(h.id,
                                       h.down   ? 1.f
                                       : h.over ? .42f
                                                : 0.f,
                                       28, .85f),
                             0.f, 1.f);
    if (group || press > .004f)
      surface(r, press);
    if (h.over || h.down || h.clicked)
      p.idle = 0;
    return h;
  }
  void play(float x, float y, float size, bool poster) {
    Rect r{x - size / 2, y - size / 2, size, size};
    if (control("play", p.playing ? "Pause" : "Play", r, poster).clicked)
      p.togglePlayback();
    if (p.playing) {
      float k = cinema() ? size / 32.f : 1.f;
      for (float a : {-5.f, 1.f})
        u.fill({x + k * a, y - 6 * k, 4 * k, 13 * k}, white(), k);
    } else {
      if (cinema()) {
        // Rounded triangle with the optical center shifted toward the tip.
        const float k = size / 64.f;
        auto d = u.draw;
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
  void skipTen(float x, float y, int dir) {
    if (control(dir < 0 ? "back" : "forward",
                dir < 0 ? "Back 10 seconds" : "Forward 10 seconds", {x - 24, y - 24, 48, 48},
                true)
            .clicked)
      p.seek(p.position + 10 * dir);
    auto d = u.draw;
    d->PathArcTo({x, y + 1}, 12, dir < 0 ? -1.5f : -1.08f, dir < 0 ? 4.22f : 4.64f, 40);
    d->PathStroke(white(), 2.3f);
    d->AddTriangleFilled({x + dir * 5, y - 11}, {x - dir * 2, y - 16}, {x - dir * 2, y - 6},
                         white());
    u.text({x - 10, y - 8, 20, 18}, "10", 12, white(), true);
  }
  void cinemaControls(Rect r, bool &overPanel) {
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
    Rect hit{track.x, track.y - 10, track.w, 28};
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
    // Observed centers fit an 8 pt endpoint inset, with a 21 pt visible thumb.
    const float inset = cinema() ? 0 : 8;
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
  void speaker(Rect r) {
    surface(r);
    const float x = r.max().x - 18, y = r.y + 23;
    if (r.w > 80)
      slider({r.x + 8, y - 4, r.w - 40, 8}, true);
    if (control("mute", p.muted ? "Unmute" : "Mute", {x - 14, y - 14, 28, 28}).clicked) {
      p.muted = !p.muted;
      if (!p.muted && p.volume == 0)
        p.volume = 1;
    }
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
    auto item = [&](const char *label, bool checked) {
      Rect row{popup.bounds.x + 6, top, popup.bounds.w - 12, 28};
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
      top += 28;
      if (h.clicked)
        ImGui::CloseCurrentPopup();
      return h.clicked;
    };
    for (auto [speed, label] : {std::pair{.5f, "0.5×"},
                                {1.f, "Normal speed"},
                                {1.25f, "1.25×"},
                                {1.5f, "1.5×"},
                                {2.f, "2×"}})
      if (item(label, p.rate == speed))
        p.rate = speed;
    if (item("Loop", p.loop))
      p.loop = !p.loop;
    if (item("Remaining time", p.remaining))
      p.remaining = !p.remaining;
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
      (inside && (io.MouseDelta.x || io.MouseDelta.y || ImGui::IsMouseClicked(0))))
    p.idle = 0;
  else
    p.idle += u.delta;
  float opacity =
      std::clamp(u.animate(ImGui::GetID("visibility"), p.idle < 3, 24, 1), 0.f, 1.f);
  p.scrubbing = false;
  bool overPanel = false;
  if (opacity > .003f) {
    Overlay hud{u, p, opacity};
    if (!u.theme.opaque)
      u.fill(r, rgb(0, unsigned(102 * opacity)));
    if ((!cinema && p.poster && !p.playing) || r.w < 186 || r.h < (cinema ? 100 : 62))
      hud.play(r.x + r.w / 2, r.y + r.h / 2, std::min({60.f, r.w, r.h}), true);
    else if (cinema)
      hud.cinemaControls(r, overPanel);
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
