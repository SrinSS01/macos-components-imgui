#include "studio.hpp"
#include "icon_index.hpp"
#include <macui/sidebar.hpp>
#include <cctype>

namespace {
using namespace Icons;
const std::vector<std::string> weights{"Light", "Regular", "Medium", "Semibold", "Bold"};

std::string categoryTitle(std::string name) {
  if (!name.empty())
    name[0] = char(std::toupper(static_cast<unsigned char>(name[0])));
  return name;
}

float width(const std::string &s, float size) {
  return ImGui::GetFont()->CalcTextSizeA(size, 1e6f, 0, s.c_str()).x;
}
// Wrap identifiers at path/word boundaries. Clip long grid labels only,
// keeping the full identifier visible in the inspector and available to copy.
float lines(Context &u, Rect r, std::string text, float size, Color ink, int limit,
            bool center) {
  const float step = size + 4;
  int row = 0;
  while (!text.empty() && row < limit) {
    std::string part = text;
    const bool last = row + 1 == limit;
    if (width(part, size) > r.w) {
      float room = r.w - (last ? width("…", size) : 0);
      const char *end = nullptr;
      ImGui::GetFont()->CalcTextSizeA(size, room, 0, text.c_str(), nullptr, &end);
      part.resize(end - text.c_str());
      auto cut = part.find_last_of(" .|/-");
      if (!last && cut != std::string::npos && cut > part.size() / 3)
        part.resize(cut + 1);
    }
    text.erase(0, part.size());
    if (last && !text.empty())
      part += "…";
    u.text({r.x, r.y + step * row++, r.w, step}, part, size, ink, center);
  }
  return row * step;
}

struct Browser {
  Index index;
  std::vector<int> matches;
  int weight = int(IconWeight::Regular);
  int category = 0, selection = 0, usage = 0;
  Sidebar overlay;
  SidebarLayout layout{};
  std::string query, copied;
  double feedback = 0;
  ScrollState scroll;
  Browser() {
    overlay.trailingOverlay = true;
    overlay.expanded = false;
    overlay.minimumDetail = 455;
    overlay.maximum = 332;
    refresh();
  }
  void refresh() {
    matches = index.find(category, query);
    // Lead with common actions and keep the remaining Forma family order.
    if (!category && query.empty()) {
      auto next = matches.begin();
      for (auto name : {"square.and.arrow.up",
                        "magnifyingglass",
                        "heart",
                        "star",
                        "bookmark",
                        "bell",
                        "gearshape",
                        "house",
                        "rectangle.grid.2x2",
                        "sidebar.squares.left",
                        "macwindow",
                        "folder",
                        "doc.text",
                        "trash",
                        "play.fill",
                        "pause.fill",
                        "backward.fill",
                        "forward.fill",
                        "music.note",
                        "headphones",
                        "speaker.wave.3.fill",
                        "person",
                        "person.2",
                        "envelope",
                        "captions.bubble",
                        "calendar",
                        "clock",
                        "camera",
                        "plus",
                        "minus",
                        "checkmark",
                        "xmark",
                        "pencil",
                        "paperplane",
                        "lock"}) {
        auto pos = std::find_if(next, matches.end(),
                                [&](int id) { return index.entries[id].name == name; });
        if (pos != matches.end()) {
          std::rotate(next, pos, pos + 1);
          ++next;
        }
      }
    }
    selection = usage = 0;
    if (matches.empty())
      overlay.expanded = false;
    scroll = {};
    feedback = 0;
  }
  void copy(Context &u, const std::string &value, const std::string &action) {
    ImGui::SetClipboardText(value.c_str());
    copied = action;
    feedback = u.time + 1.4;
  }
  void action(Context &u, Rect box, const std::string &title, const std::string &value,
              Style style = Style::Standard) {
    const bool done = copied == title && u.time < feedback;
    if (u.button(title.c_str(), box, done ? "Copied" : title, style))
      copy(u, value, title);
  }
};

Browser &browser() {
  static Browser b;
  return b;
}

void inspector(Context &u, Browser &b, Rect panel, const Entry &e) {
  const auto muted = u.theme.muted();
  Rect area = panel.inset(22);
  auto row = [&](float y, float h) { return Rect{area.x, y, area.w, h}; };
  float y = area.y;
  strong(u, {area.x, y, area.w - 68, 30}, "Preview", 18);
  if (u.button("close-preview", {area.max().x - 61, y, 61, 29}, "Done", Style::Standard))
    b.overlay.expanded = false;
  y += 58;
  float preview = std::min(104.f, area.h * .17f);
  const float cx = std::round(area.x + area.w / 2);

  icons().draw(u, e.name, {cx - preview / 2, y, preview, preview}, u.theme.ink(),
               IconWeight(b.weight));
  y += preview + 20;
  y += lines(u, row(y, 0), e.name, 16, u.theme.ink(), 6, true) + 6;
  auto kind =
      std::string("Forma Symbols") + "  ·  " + categoryTitle(std::string(e.icon->style));
  u.text(row(y, 20), kind, 12, muted, true);
  y += 36;
  separator(u, row(y, 1));
  y += 14;
  const float actions = area.max().y - 79;
  float limit = actions - 10;
  auto detail = [&](const std::string &text, Color col, int count = 2) {
    int room = std::min(count, int((limit - y) / 17));
    if (room > 0)
      y += lines(u, row(y, 0), text, 13, col, room, false) + 6;
  };
  detail(std::string(e.icon->category), muted);
  detail(weights[b.weight] + " · " + e.code, muted);
  if (!e.examples.empty() && limit - y >= 54) {
    strong(u, row(y, 19), "Used in", 12, muted);
    y += 24;
    if (e.examples.size() > 1) {
      std::vector<std::string> labels;
      for (const auto &ex : e.examples)
        labels.push_back(ex.title);
      u.menu("Use", row(y, 27), labels, b.usage);
      y += 32;
    }
    const auto &ex = e.examples.at(b.usage);
    if (!ex.glyph.empty()) {
      limit -= 42;
      b.action(u, row(actions - 42, 31), "Copy C++ glyph", "IconGlyph::" + ex.glyph);
    }
    if (e.examples.size() == 1)
      detail(ex.title, u.theme.ink(), 3);
    if (!ex.weight.empty())
      detail(ex.points + " pt · " + ex.weight, muted);
    detail(ex.path, muted, 3);
  }
  if (!e.icon->aliases.empty()) {
    std::string aliases(e.icon->aliases);
    for (auto i = aliases.find('|'); i != std::string::npos; i = aliases.find('|', i + 2))
      aliases.replace(i, 1, ", ");
    detail("Also named " + aliases, muted, 3);
  }
  b.action(u, row(actions, 34), "Copy name", e.name, Style::Prominent);
  b.action(u, row(actions + 44, 31), "Copy C++",
           "MacUI::icons().draw(ui, \"" + e.name +
               "\", box, ui.theme.ink(), MacUI::IconWeight::" + weights[b.weight] + ");");
}
} // namespace

float iconLayout(Context &u, Rect host) {
  auto &b = browser();
  if (ImGui::IsKeyPressed(ImGuiKey_Escape) && !ImGui::GetIO().WantTextInput &&
      !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup))
    b.overlay.expanded = false;
  b.overlay.width = std::clamp(std::round(host.w * .32f), 262.f, 332.f);
  b.layout = b.overlay.layout(u, "icon-details", host);
  return host.max().x - b.layout.pane.x;
}

void iconInspector(Context &u) {
  auto &b = browser();
  b.overlay.draw(u, "icon-details", b.layout, [&](Rect panel) {
    if (!b.matches.empty())
      inspector(u, b, panel, b.index.entries[b.matches[b.selection]]);
  });
}

void iconCatalogue(Context &u, Rect r) {
  auto &b = browser();
  const float right = std::min(r.max().x, b.layout.pane.x - 28);
  const float space = right - r.x;
  const auto muted = u.theme.muted();
  const bool reset = b.weight != int(IconWeight::Regular) || b.category || !b.query.empty();
  const bool open = b.layout.fraction > 0;
  const float end = right - (open ? 0 : 99);
  const float searchWidth = end - r.x - (reset ? 66 : 0);
  bool changed = field(u, "Search icons", {r.x, r.y, searchWidth, 30}, b.query, Field::Search,
                       "Search icons, aliases or uses");
  if (reset &&
      u.button("reset", {r.x + searchWidth + 5, r.y, 58, 30}, "Reset", Style::Borderless)) {
    b.query.clear();
    b.weight = int(IconWeight::Regular);
    b.category = 0;
    changed = true;
  }
  if (!open && !b.matches.empty() && u.button("preview", {right - 87, r.y, 87, 30}, "Preview"))
    b.overlay.expanded = true;
  float y = r.y + 44;
  const float categoryWidth = std::min(210.f, (space - 113) * .58f);
  if (u.menu("Category", {r.x, y, categoryWidth, 27}, b.index.categories, b.category))
    changed = true;
  u.menu("Icon weight",
         {r.x + categoryWidth + 10, y, std::min(144.f, space - categoryWidth - 113), 27},
         weights, b.weight);
  if (changed)
    b.refresh();
  int total = int(b.matches.size());
  std::string count = std::to_string(total);
  if (total > 999)
    count.insert(count.size() - 3, ",");
  count += total == 1 ? " icon" : " icons";
  strong(u, {right - 93, y, 93, 27}, count, 13, muted, true);
  Rect grid{r.x, r.y + 86, r.w, r.h - 86};
  if (!total) {
    grid.w = space;
    strong(u, grid, "No matching icons", 17, muted, true);
    return;
  }
  if (!ImGui::GetIO().WantTextInput && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) {
    const auto &selected = b.index.entries[b.matches[b.selection]];
    if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_C))
      b.copy(u, selected.name, "Copy name");
  }
  // Keep columns fixed when the pane opens. Clip input and the scrollbar to
  // the exposed region, while drawing the live, full-width backdrop below it.
  const int columns = std::max(1, int((grid.w - 10) / 110));
  const float pitch = (grid.w - 10) / columns;
  const float step = 98;
  group(u, grid);
  Rect viewport = grid.inset(5), active = viewport;
  active.w = std::min(active.w, b.layout.pane.x - active.x);

  scroll(u, "Icons", active, std::ceil(float(total) / columns) * step, b.scroll,
         [&](float offset) {
           u.draw->PushClipRect(viewport.min(), viewport.max(), false);
           int first = int(offset / step) * columns;
           int end = std::min(total, int(std::ceil((offset + viewport.h) / step)) * columns);
           for (int i = first; i < end; ++i) {
             int index = b.matches[i];
             const auto &e = b.index.entries[index];
             const auto &title = e.name;
             Rect box{viewport.x + i % columns * pitch + 3,
                      viewport.y + i / columns * step - offset + 3, pitch - 8, step - 6};
             ImGui::PushID(index);
             Hit h{};
             Rect target = box;
             target.w = std::min(box.w, active.max().x - box.x - 9);
             if (target.w > 0)
               h = u.hit("Icon", target, "button", title.c_str());
             if (h.clicked || (h.focus && ImGui::GetIO().NavVisible)) {
               if (b.selection != i) {
                 b.feedback = 0;
                 b.usage = 0;
               }
               b.selection = i;
               if (h.clicked)
                 b.overlay.expanded = true;
             }
             if (h.over && ImGui::IsMouseDoubleClicked(0))
               b.copy(u, e.name, "Copy name");
             if (b.selection == i) {
               u.fill(box, (u.theme.accent & 0xffffff) | rgb(0, u.theme.dark ? 55 : 26), 10);
               u.outline(box, u.theme.accent, 10, 1.4f);
             } else if (h.over)
               u.fill(box, secondary(u), 10);
             float cx = std::round(box.x + box.w / 2);
             icons().draw(u, e.name, {cx - 18, std::round(box.y) + 10, 36, 36}, u.theme.ink(),
                          IconWeight(b.weight));
             lines(u, {box.x + 5, box.y + 54, box.w - 10, 32}, title, 11, u.theme.ink(), 2,
                   true);
             if (h.over && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
               tooltip(u, target, title);
             ImGui::PopID();
           }
           u.draw->PopClipRect();
         });
}
