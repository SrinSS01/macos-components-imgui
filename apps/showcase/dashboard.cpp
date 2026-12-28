#include "studio.hpp"
#include <macui/sidebar.hpp>
#include <macui/window.hpp>
#include <algorithm>
#include <cctype>
#include <fstream>
#include <filesystem>
#include <stdexcept>
void sidebarLab(Context &, Rect, const SidebarLayout &);
void windowPage(Context &, Rect);
void scrollEdgePage(Context &, Rect, const std::function<void(Rect)> &);
void scrollEdgeProbe(Context &, Rect, int);
void catalogue(Context &, Rect);
void componentPage(Context &, Rect, int, int, float);
namespace {
struct Page {
  const char *name, *keywords;
};
constexpr Page pages[] = {
    {"Liquid Glass", "material lens refraction lighting vibrancy backdrop merge tint"},
    {"Buttons",
     "continue icon push circular help toggle disclosure default secondary destructive"},
    {"Controls",
     "switch checkbox radio slider stepper segmented progress level spinner activity mixed"},
    {"Text & Pickers",
     "text search field input combo number numeric time date color editor multiline secure"},
    {"Menus & Popovers",
     "popup context submenu dropdown tooltip shortcut notification pull-down"},
    {"Dialogs", "alert sheet modal confirmation information panel"},
    {"Lists & Tables", "tree outline navigation scroll split tabs breadcrumbs collection path "
                       "inspector drag empty"},
    {"Type & Color", "typography labels tokens accents"},
    {"Motion", "animation spring damping velocity trajectory"},
    {"Comparison", "validation diff native reference heatmap overlay error metrics"},
    {"Diagnostics", "GPU benchmark Vulkan WebGPU WebGL performance"},
    {"Appearance",
     "settings light dark contrast transparency accessibility reduce motion scale accent size"},
    {"Windows", "chrome traffic lights file chooser selection title toolbar resize menu bar "
                "back forward navigation arrows"},
    {"Catalogue", "individual components samples preview"},
    {"Video Player",
     "Apple TV media movie playback play pause audio volume seek timeline glass subtitles"},
    {"Sidebar Glass", "scroll glass overlap reflection transmission light gallery navigation"},
    {"Scroll Edge", "detail toolbar header scrolling opacity opaque blur fixed navigation"}};
struct Browser {
  std::string search;
  int page = 0, accent = 0, size = 2, scale = 0;
  bool disabled = false;
  Sidebar nav;
  std::vector<int> back, forward;
  void visit(int target) {
    if (target == page)
      return;
    back.push_back(page);
    forward.clear();
    page = target;
  }
  void navigate(NavigationAction action) {
    if (action == NavigationAction::None)
      return;
    const bool previous = action == NavigationAction::Back;
    auto &from = previous ? back : forward;
    if (!from.empty()) {
      (previous ? forward : back).push_back(page);
      page = from.back();
      from.pop_back();
    }
  }
  Browser() {
    nav.toggleOrigin = {102, 13};
    nav.minimum = 200;
    nav.maximum = 300;
    nav.minimumDetail = 730;
  }
  ScrollState side;
};
void emblem(Context &u, Rect r) {
  for (int i = 2; i >= 0; i--) {
    float x = r.x + r.w / 2, y = r.y + 10 + i * 7;
    auto c = rgb(i == 2 ? 0x4444d1 : i == 1 ? 0x4285ff : 0x60c9ff);
    u.draw->AddQuadFilled({x - 17, y}, {x, y - 8}, {x + 17, y}, {x, y + 8}, c);
    u.draw->AddQuad({x - 17, y}, {x, y - 8}, {x + 17, y}, {x, y + 8}, rgb(0xffffff, 200), 1);
  }
}
void icon(Context &u, int i, float x, float y, Color c) {
  auto d = u.draw;
  auto line = [&](float a, float b, float f, float g) {
    d->AddLine({x + a, y + b}, {x + f, y + g}, c, 1.55f);
  };
  auto box = [&](float a, float b, float w, float h, float radius = 2) {
    u.outline({x + a, y + b, w, h}, c, radius, 1.5f);
  };
  auto circle = [&](float a, float b, float radius) {
    d->AddCircle({x + a, y + b}, radius, c, 24, 1.5);
  };
  switch (i) {
  case 0:
    circle(-2, -2, 6);
    circle(3, 3, 5);
    break;
  case 1:
    box(-8, -5, 16, 10, 5);
    d->AddCircleFilled({x, y}, 2, c);
    break;
  case 2:
    for (int j : {-5, 0, 5}) {
      line(-7, j, 7, j);
      int k = j == 0 ? 3 : -3;
      d->AddCircleFilled({x + k, y + j}, 2.25f, c);
    }
    break;
  case 3:
    box(-8, -6, 16, 12);
    line(-5, 0, -2, 0);
    line(1, -3, 1, 3);
    break;
  case 4:
    box(-8, -7, 16, 14);
    line(-5, -3, 4, -3);
    line(-5, 0, 2, 0);
    line(-5, 3, 3, 3);
    break;
  case 5:
    box(-8, -7, 16, 14, 4);
    line(-2, -2, 2, -2);
    line(-4, 3, 4, 3);
    break;
  case 6:
    box(-8, -7, 16, 14);
    line(-3, -6, -3, 6);
    line(-7, -2, 7, -2);
    line(-7, 2, 7, 2);
    break;
  case 7:
    line(-7, 6, -2, -6);
    line(-2, -6, 3, 6);
    line(-5, 1, 1, 1);
    line(6, 0, 6, 6);
    break;
  case 8:
    for (int j = 0; j < 3; j++)
      circle(j * 5 - 5, 0, 3 + j);
    break;
  case 9:
    box(-8, -7, 16, 14);
    line(0, -8, 0, 8);
    line(-5, -3, -3, -3);
    line(3, 3, 5, 3);
    break;
  case 12:
    box(-8, -6, 16, 13);
    line(-8, -2, 8, -2);
    break;
  case 16:
    box(-8, -7, 16, 14, 3);
    line(-8, -2, 8, -2);
    line(-4, 2, 4, 2);
    break;
  case 15:
    box(-8, -7, 16, 14, 3);
    line(-2, -6, -2, 6);
    line(-6, -3, -4, -3);
    line(-6, 0, -4, 0);
    break;
  case 14:
    box(-9, -7, 18, 14, 4);
    d->AddTriangleFilled({x - 2, y - 3.5f}, {x + 4, y}, {x - 2, y + 3.5f}, c);
    break;
  case 13:
    for (int j : {-7, 1})
      for (int k : {-7, 1})
        box(j, k, 6, 6, 1);
    break;
  case 10:
    line(-8, 1, -4, 1);
    line(-4, 1, -1, -6);
    line(-1, -6, 2, 6);
    line(2, 6, 4, 0);
    line(4, 0, 8, 0);
    break;
  default:
    circle(0, 0, 7);
    circle(0, 0, 3);
    for (int k = 0; k < 8; k++) {
      float a = k * .785398f;
      line(6 * std::cos(a), 6 * std::sin(a), 8 * std::cos(a), 8 * std::sin(a));
    }
  }
}
std::string lower(std::string s) {
  for (auto &c : s)
    c = char(std::tolower((unsigned char)c));
  return s;
}
void sidebarContents(Context &u, Browser &b, Rect pane) {
  const float x = pane.x, y0 = pane.y, w = pane.w;
  // Match the 12 pt spaces above and below the 14 pt window buttons.
  constexpr float inset = 6, bottom = 48, step = 32;
  constexpr float searchY = 12 + 14 + 12, searchHeight = 28;
  constexpr float sectionStart = searchY + searchHeight + 8, top = sectionStart - inset;
  const Rect viewport = pane.inset(inset);
  auto filter = lower(b.search);
  std::vector<int> matches;
  for (int i : {0, 13, 1, 2, 3, 4, 5, 6, 12, 14, 7, 8, 15, 16, 9, 10, 11})
    if (lower(std::string(pages[i].name) + " " + pages[i].keywords).find(filter) !=
        std::string::npos)
      matches.push_back(i);
  const float height = top + matches.size() * step + (filter.empty() ? 96 : 28) + bottom;
  // Draw search after the list's blur pass, outside the rows' input clip.
  ScrollHeader header{top, HeaderMode::Blur, 0, [&](Rect bar) {
    Rect search{bar.x + 4, bar.y + searchY - inset, bar.w - 8, searchHeight};
    if (field(u, "Find component", search, b.search, Field::SearchOnGlass, "Search components"))
      b.side = {};
    else if (!u.disabled && ImGui::IsItemFocused() && !filter.empty() &&
             ImGui::IsKeyPressed(ImGuiKey_Enter) && !matches.empty())
      b.visit(matches.front());
  }, true};
  ScrollFooter footer{bottom, [&](Rect bar) {
    emblem(u, {x + 14, bar.y + 6, 36, 36});
    strong(u, {x + 60, bar.y + 5, w - 68, 20}, "MacUI", 14);
    u.text({x + 60, bar.y + 23, w - 68, 18}, "macOS 26.5.2 · 25F84", 11, u.theme.muted());
  }};
  // Keep keyboard focus clear of the overlaid chrome. Wait until the
  // current pass is complete before changing the scroll coordinate.
  float reveal = 0;
  auto revealFocus = [&](Rect row) {
    if (!ImGui::IsItemFocused() || !ImGui::GetIO().NavVisible)
      return;
    reveal = std::min(0.f, row.y - viewport.y - top) +
             std::max(0.f, row.max().y - (viewport.max().y - bottom));
  };
  auto body = [&](float scroll) {
    float y = y0 + sectionStart - scroll;
    if (matches.empty())
      u.text({x + 16, y, w - 20, 32}, "No components found", 13, u.theme.muted());
    for (int i : matches) {
      if ((filter.empty() && (i == 0 || i == 1 || i == 8)) ||
          (!filter.empty() && i == matches.front())) {
        if (i && filter.empty())
          y += 6;
        strong(u, {x + 16, y, w - 24, 28},
               !filter.empty() ? "Results"
               : i == 0        ? "Explore"
               : i == 1        ? "Components"
                               : "Laboratory",
               11, u.theme.muted());
        y += 28;
      }
      Rect box{x + 10, y + (step - 24) * .5f, w - 20, 24};
      if (sidebarItem(
              u, pages[i].name, box, pages[i].name, b.page == i,
              [&](ImVec2 center, Color ink) { icon(u, i, center.x, center.y, ink); }))
        b.visit(i);
      revealFocus(box);
      y += step;
    }
  };
  scroll(u, "catalogue", viewport, height, b.side, body, header, footer);
  if (reveal != 0)
    b.side = {std::clamp(b.side.y + reveal, 0.f, std::max(0.f, height - viewport.h)), 0};
}
void appearanceSettings(Context &u, Browser &b, Rect r) {
  float h = std::min(69.f, r.h / 9);
  group(u, {r.x, r.y, r.w, h * 9});
  auto row = [&](int i, std::string name, float w) {
    setting(u, {r.x, r.y + i * h, r.w, h}, name, i == 8);
    return r.relative({r.w - w - 19, (i + .5f) * h - 12, w, 24});
  };
  auto a = row(0, "Accent color", 256);
  for (int i = 0; i < 8; i++) {
    float x = a.x + i * 32;
    ImGui::PushID(i);
    if (u.hit("accent", {x, a.y, 26, 24}, "radio", accents[i].name.data()).clicked)
      b.accent = i;
    ImGui::PopID();
    u.draw->AddCircleFilled({x + 13, a.y + 12}, 10, rgb(accents[i].srgb), 28);
    if (i == b.accent)
      u.draw->AddCircle({x + 13, a.y + 12}, 12, u.theme.ink(), 28, 1.5f);
  }
  u.menu("size", row(1, "Button and switch size", 155),
         {"Mini", "Small", "Regular", "Large", "Extra Large"}, b.size);
  segments(u, "scale", row(2, "Button preview zoom", 155), {"1×", "1.5×", "2×"}, b.scale);
  u.toggle("contrast", row(3, "Increase contrast", 54), u.theme.contrast);
  u.toggle("opaque", row(4, "Reduce transparency", 54), u.theme.opaque);
  u.toggle("reduce", row(5, "Reduce motion", 54), u.theme.reduceMotion);
  u.toggle("disable", row(6, "Disable example controls", 54), b.disabled);
  u.toggle("key", row(7, "Active glass appearance", 54), u.theme.active);
  u.text(row(8, "Display backing scale", 155),
         number(ImGui::GetIO().DisplayFramebufferScale.x, 2) + "×", 13, u.theme.muted(), true);
}
void diagnostics(Context &u, Rect r, App &app) {
  static std::array<float, 180> history{};
  std::rotate(history.begin(), history.begin() + 1, history.end());
  history.back() = std::max(0., app.gpu);
  group(u, {r.x, r.y, r.w, 185});
  strong(u, {r.x + 20, r.y + 14, r.w - 40, 24},
         "GPU time   ·   " + (app.gpu < 0 ? "Unavailable" : number(app.gpu, 3) + " ms"));
  for (int i = 0; i < 4; i++)
    separator(u, {r.x + 20, r.y + 57 + i * 34, r.w - 40, 1});
  for (int i = 1; i < history.size(); i++) {
    auto p = [&](int j) {
      return ImVec2{r.x + 20 + (r.w - 40) * j / 179,
                    r.y + 159 - std::min(history[j] * 6, 102.f)};
    };
    u.draw->AddLine(p(i - 1), p(i), u.theme.accent, 2);
  }
  float h = std::min((r.h - 209) / 6, 56.f);
  group(u, {r.x, r.y + 209, r.w, h * 6});
  int i = 0;
  auto item = [&](std::string name, std::string value) {
    Rect row{r.x, r.y + 209 + h * i, r.w, h};
    setting(u, row, name, i == 5);
    u.text({row.x + r.w * .48f, row.y, r.w * .5f, h}, value, 13, u.theme.muted());
    i++;
  };
  item(app.graphicsAPI + " device", app.device);
  item("Frame rate", number(ImGui::GetIO().Framerate, 1) + " fps");
  item("Draw vertices", std::to_string(ImGui::GetIO().MetricsRenderVertices));
  item("Rendering", "UNORM scene   /   sRGB backdrop");
  item("Reference", "macOS 26.5.2   /   25F84");
  item("Validation", "See Comparison for individual results");
}
} // namespace
void App::draw() {
  windowAction = WindowAction::None;
  dragExclusions.clear();
  static Context u;
  if (frame == 1 && !sample.empty())
    u = Context{};
  u.begin(limit ? frame / 60. : ImGui::GetTime(), submitGlass);
  if (!sample.empty()) {
    fixture(u, *this);
    u.end();
    return;
  }
  static Browser b;
  if (frame == 1)
    for (int i = 0; i < std::size(pages); i++)
      if (page == std::to_string(i) || lower(page) == lower(pages[i].name))
        b.page = i;
  auto screen = ImGui::GetIO().DisplaySize;
  if (frame == 1) {
    b.side.y = float(sidebarScroll);
    b.nav.expanded = sidebarMode != "closed" && sidebarMode != "expand";
    u.theme.dark = appearance == "dark";
  }
  if (frame == 2 && (sidebarMode == "expand" || sidebarMode == "collapse"))
    b.nav.expanded = sidebarMode == "expand";
  if (edgeOffset >= 0) {
    auto layout = b.nav.layout(u, "navigation", {0, 0, screen.x, screen.y});
    scrollEdgeProbe(u, layout.detail, edgeOffset);
    u.end();
    return;
  }
  if (sidebarProbe) {
    // Paired with reference/measurements/sidebar/Sidebar.swift --spill.
    auto layout = b.nav.layout(u, "navigation", {0, 0, screen.x, screen.y});
    u.fill({0, 0, screen.x, screen.y}, rgb(u.theme.dark ? 0x1e1e1e : 0xffffff));
    if (!sidebarNeutral) {
      constexpr int primaries[] = {0xff0000, 0x00ff00, 0x0000ff};
      for (int i = 0; i < 3; ++i)
        u.fill({layout.detail.x + sidebarGap, 260.f + i * 164, 144, 112}, rgb(primaries[i]));
    }
    b.nav.draw(u, "navigation", layout, [](Rect) {}, 28);
    u.end();
    return;
  }
  pollVideo();
  if (!videoPath.empty())
    b.visit(14);
  if (b.page == 14 && (expanded || !playerReference.empty())) {
    ImGui::PushID(14);
    playerPage(u, {0, 0, screen.x, screen.y});
    ImGui::PopID();
  } else {
    const int modifiers =
        ImGuiMod_Ctrl | (ImGui::GetIO().ConfigMacOSXBehaviors ? ImGuiMod_Super : ImGuiMod_Alt);
    b.nav.shortcut = modifiers | ImGuiKey_S;
    u.theme.accent = rgb(accents[b.accent].srgb);
    auto layout = b.nav.layout(u, "navigation", {0, 0, screen.x, screen.y});

    u.fill({0, 0, screen.x, screen.y}, rgb(u.theme.dark ? 0x1c1c1e : 0xf6f6f8));
    float x = layout.detail.x + 28, w = screen.x - x - 28;
    const float historyX = std::max(x, layout.toggle.max().x + 16);
    const float lift = std::round(13 * (1 - layout.fraction));
    NavigationAction navigationAction{};
    auto toolbar = [&](Rect bar) {
      bar.y -= lift;
      Rect history{historyX, bar.y + 22, 73, 36};
      navigationAction = navigation(u, "page-history", history, !b.back.empty(),
                                    !b.forward.empty());
      const float titleX = history.max().x + 16;
      strong(u, {titleX, bar.y + 20, x + w - titleX - 230, 41}, pages[b.page].name, 26);
      int mode = u.theme.dark;
      if (segments(u, "appearance", {x + w - 156, bar.y + 28, 156, 27}, {"Light", "Dark"}, mode))
        u.theme.dark = mode;
    };
    if (b.page == 16)
      scrollEdgePage(u, {layout.detail.x, 0, layout.detail.w, screen.y - 52}, toolbar);
    else
      toolbar({layout.detail.x, 0, layout.detail.w, 80});
    if (!ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup) &&
        !ImGui::GetIO().WantTextInput) {
      const bool mac = ImGui::GetIO().ConfigMacOSXBehaviors;
      if (ImGui::IsKeyChordPressed(mac ? ImGuiMod_Ctrl | ImGuiKey_LeftBracket
                                       : ImGuiMod_Alt | ImGuiKey_LeftArrow))
        navigationAction = NavigationAction::Back;
      if (ImGui::IsKeyChordPressed(mac ? ImGuiMod_Ctrl | ImGuiKey_RightBracket
                                       : ImGuiMod_Alt | ImGuiKey_RightArrow))
        navigationAction = NavigationAction::Forward;
    }
    if (b.page <= 7) {
      Rect settings{x + w - 201, 27 - lift, 32, 29};
      if (u.button("settings", settings, "", Style::Circular))
        b.visit(11);
      icon(u, 11, settings.x + 16, settings.y + 14, u.theme.ink());
      tooltip(u, settings, "Appearance settings");
    }
    Rect content{x, 79, w, screen.y - 131};
    ImGui::PushID(b.page);
    u.disabled = b.disabled && b.page >= 1 && b.page <= 6;
    if (!b.page)
      opticsLab(u, content);
    else if (b.page <= 7)
      componentPage(u, content, b.page, b.size, 1 + .5f * b.scale);
    else if (b.page <= 9)
      comparison(u, content, b.page == 8);
    else if (b.page == 10)
      diagnostics(u, content, *this);
    else if (b.page == 12)
      windowPage(u, content);
    else if (b.page == 14)
      playerPage(u, content);
    else if (b.page == 15)
      sidebarLab(u, content, layout);
    else if (b.page == 13)
      catalogue(u, content);
    else if (b.page == 11)
      appearanceSettings(u, b, content);
    u.disabled = false;
    ImGui::PopID();
    b.navigate(navigationAction);
    separator(u, {x, screen.y - 37, w, 1});
    u.draw->AddCircleFilled({x + 4, screen.y - 18}, 3.5f, rgb(0x30b751), 16);
    u.text({x + 14, screen.y - 35, w * .49f, 34}, graphicsAPI + "   ·   " + device, 11,
           u.theme.muted());
    std::string timing = "GPU  " + (gpu < 0 ? std::string("—") : number(gpu, 2) + " ms") +
                         "       " + number(ImGui::GetIO().Framerate, 0) + " fps";
    u.text({x + w - 170, screen.y - 35, 175, 34}, timing, 11, u.theme.muted(), true);
    // The live detail scene is complete before the renderer samples it. The
    // comparison browser remains an isolated inspector for native images.
    b.nav.extendBackground = b.page != 9;
    b.nav.draw(u, "navigation", layout, [&](Rect pane) { sidebarContents(u, b, pane); }, 28);
    if (layout.detail.x < 95) {
      Glass plate{9, 9, 82, 36, 18};
      plate.capsule = true;
      plate.lens = plate.radius;
      u.glass(plate);
    }
    windowAction = trafficLights(u, "host", {27, 27}, maximized, nativeWindow);
    if (nativeWindow) {
      // The scroller registers even its clipped rows. Only exposed controls
      // should prevent dragging from the empty part of the window header.
      for (const auto &item : u.semantics) {
        if (item.bounds.y >= dragHeight || item.bounds.max().y <= 0)
          continue;
        if (item.role == "navigation")
          continue;
        dragExclusions.push_back(item.bounds.inset(-3));
      }
      if (ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup))
        dragExclusions.push_back({0, 0, screen.x, dragHeight});
    }
  }
  windowDark = u.theme.dark;
  if (b.page != 14)
    suspendPlayer();
#ifdef __EMSCRIPTEN__
  page = pages[b.page].name;
#endif
  // Hidden dashboard captures send ordinary pointer input to the actual
  // widget. Resolve its position once, before the track starts responding.
  const size_t step = (frame - 1) / clickFrames;
  bool click = step < clicks.size() && (frame - 1) % clickFrames == 0;
  const int holdStart = int(clicks.size()) * clickFrames + 1;
  if (click || (frame == holdStart && !hold.empty())) {
    const auto &name = click ? clicks[step] : hold;
    const auto item =
        std::find_if(u.semantics.rbegin(), u.semantics.rend(), [&](const auto &e) {
          return e.name == name && !e.disabled &&
                 (click || e.role == "button" || e.role == "switch" || e.role == "slider" ||
                  e.role == "menuitem");
        });
    if (item == u.semantics.rend())
      throw std::runtime_error("No matching enabled control named " + name);
    auto r = item->bounds;
    float fraction = item->role == "slider" ? std::stof(item->value) / 100 : .5f;
    const float pad = std::min(r.h * .625f, r.w * .5f);
    holdPoint = {r.x + pad + fraction * (r.w - 2 * pad), r.y + r.h / 2};
  }
  u.end();
}
