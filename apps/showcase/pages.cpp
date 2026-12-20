#include "studio.hpp"
namespace {
struct Rows {
  Context &u;
  Rect r;
  float h;
  Rows(Context &u, Rect r, float n) : u(u), r(r), h(std::min(70.f, r.h / n)) {
    group(u, {r.x, r.y, r.w, h * n});
  }
  Rect operator()(int row, const std::string &title, float w = 210, float height = 24) {
    float y = r.y + row * h;
    setting(u, {r.x, y, r.w, h}, title, y + 2 * h > r.max().y + .5f);
    return {r.max().x - 18 - w, y + (h - height) / 2, w, height};
  }
};
void buttons(Context &u, Rect r, int size, float zoom) {
  static bool selected = true, expanded = false;
  static int action = 0;
  static std::string last = "Activate a button";
  auto s = sizes[size];
  Rows rows(u, r, 9);
  auto draw = [&](int i, const char *title, const char *label, Style style, float width = 0.f) {
    auto box = rows(i, title, (width ? width : s.width) * zoom, s.height * zoom);
    u.theme.size = s.font / 13 * zoom;
    if (u.button(title, box, label, style)) {
      last = std::string(title) + " clicked";
      action++;
      if (i == 6)
        selected = !selected;
    }
    u.theme.size = 1;
  };
  draw(0, "Standard", "Continue", Style::Standard);
  draw(1, "Default action", "Continue", Style::Prominent);
  draw(2, "Destructive", "Delete", Style::Destructive, s.width);
  draw(3, "Borderless", "Continue", Style::Borderless);
  draw(4, "Icon", "+", Style::Standard, s.height + 9);
  draw(5, "Help", "?", Style::Circular, s.height);
  draw(6, "Toggle button", "Pin", selected ? Style::Prominent : Style::Standard);
  if (disclosure(u, "details", rows(7, "Disclosure", 24), expanded))
    last = expanded ? "Expanded" : "Collapsed";
  auto b = rows(8, expanded ? "Selected action" : "Events", 280);
  u.text(b, last + "   ·   " + std::to_string(action), 13, u.theme.muted(), true);
}
void controls(Context &u, Rect r, int size) {
  static int mark = 1, mixed = 2, radio = 1, segment = 1, n = 12;
  static bool on = true;
  static float v = .5f;
  Rows a(u, r, 9);
  u.toggle("Allow notifications", a(0, "Switch", 54), on, static_cast<ControlSize>(size));
  check(u, "check", a(1, "Checkbox", 96, 16), "Enable", mark);
  check(u, "mixed", a(2, "Mixed state", 96, 16), "All items", mixed);
  auto x = a(3, "Radio group", 185, 16);
  for (int i = 0; i < 2; i++) {
    int value = radio == i;
    const char *name = i ? "Private" : "Public";
    if (check(u, name, {x.x + 100 * i, x.y, 80, 16}, name, value, true))
      radio = i;
  }
  slider(u, "volume", a(4, "Slider   ·   " + number(v * 100, 0) + "%", 210, 16), v);
  stepper(u, "step", a(5, "Stepper   ·   " + std::to_string(n), 20, 26), n);
  segments(u, "seg", a(6, "Segmented control", 204), {"One", "Two", "Three"}, segment);
  progress(u, a(7, "Progress", 210, 20), v);
  auto b = a(8, "Activity and capacity", 210, 32);
  spinner(u, {b.x, b.y, 32, 32});
  level(u, {b.x + 50, b.y + 8, 160, 18}, v);
}
void inputs(Context &u, Rect r) {
  static std::string s = "Hello", pw = "Hello", search, amount = "42", cb = "One",
                     editor = "Notes\nType a second line";
  static int year = 2024, m = 1, d = 1, h = 12, min = 34, sec = 56;
  static Color c = rgb(0x4488cc);
  Rows a(u, r, 9);
  field(u, "name", a(0, "Text field"), s, Field::Text, "Name");
  field(u, "secret", a(1, "Secure field"), pw, Field::Secure, "Password");
  field(u, "search", a(2, "Search field"), search, Field::Search, "Search");
  auto b = a(3, amount.empty() ? "Number required" : "Numeric input");
  field(u, "count", b, amount, Field::Numeric, "Enter a value");
  if (amount.empty())
    u.outline(b.inset(-1), rgb(0xe0383e), 7, 2);
  combo(u, "combo", a(4, "Combo box"), cb, {"One", "Two", "Three"});
  datePicker(u, "date", a(5, "Date", 98, 26), year, m, d);
  timePicker(u, "time", a(6, "Time", 103, 26), h, min, sec);
  colorPicker(u, "color", a(7, "Color well", 44), c);
  field(u, "notes", a(8, "Multiline editor", 330, 48), editor, Field::Multiline);
}
void menus(Context &u, Rect r) {
  static bool pop = true, noticeOn = true;
  static int choice = 0, action = 0;
  const std::vector<Command> items{
      {"New item", "⌘N", 1},
      {"Duplicate", "⌘D", 2},
      {""},
      {"Show preview", "", 3, noticeOn},
      {"Export", "", 0, false, false, {{"PNG", "", 4}, {"PDF", "", 5}}},
      {"Unavailable", "", 6, false, true}};
  Rows a(u, r, 8);
  u.menu("options", a(0, "Pop-up button", 150), {"Options", "Downloads", "Desktop"}, choice);
  int selected = commands(u, "Actions", a(1, "Pull-down menu", 100), items);
  auto t = a(2, "Context menu", 175);
  u.fill(t, secondary(u), 7);
  u.text(t, "Right-click here", 13, 0, true);
  if (auto event = commands(u, "context", t, items, true))
    selected = event;
  if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_N))
    selected = 1;
  if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_D))
    selected = 2;
  if (selected) {
    action = selected;
    if (action == 3)
      noticeOn = !noticeOn;
  }
  Rect tip = a(3, "Tooltip", 102);
  u.button("hover", tip, "Hover here");
  tooltip(u, tip, "This is a tooltip");
  u.toggle("details", a(4, "Popover", 54), pop);
  if (pop)
    u.popover({r.x + r.w * .45f, r.y + a.h * 4 + 14, 160, 64}, "Details");
  if (noticeOn)
    notice(u, {r.x + 30, r.y + a.h * 6 + 4, r.w - 60, 66}, "Preview",
           action ? "Selected command " + std::to_string(action)
                  : "Choose an action or use the context menu.");
}
void dialogs(Context &u, Rect r) {
  static bool open = false;
  static int index = 0, reply = 0;
  const char *names[] = {"Alert", "Sheet", "Floating panel", "Confirmation", "Information"};
  Rows a(u, r, 6);
  for (int i = 0; i < 5; i++)
    if (u.button(names[i], a(i, names[i], 122), "Show")) {
      open = true;
      index = i;
    }
  u.text(a(5, "Last response", 200),
         !reply      ? "None"
         : reply > 0 ? "Confirmed"
                     : "Cancelled",
         13, u.theme.muted(), true);
  if (int answer = dialog(u, "present", open, (Presentation)index, names[index],
                          index == 3 ? "Save the current settings?"
                                     : "Preview of the selected presentation.",
                          index == 3 ? "Save" : "OK"))
    reply = answer;
}
void data(Context &u, Rect r) {
  static std::vector<Row> list, tree{{"Library", "2 folders", 0, true},
                                     {"Pictures", "2 items", 1, true},
                                     {"Coast", "JPEG", 2},
                                     {"Lake", "PNG", 2},
                                     {"Documents", "1 item", 1, true},
                                     {"Notes", "Text", 2},
                                     {"Archive", "Folder"}};
  if (list.empty())
    for (int i = 0; i < 60; i++)
      list.push_back({"Sample " + std::to_string(i + 1), i % 2 ? "Image" : "Document"});
  static int tab = 0, path = 2, sel = 0;
  static ScrollState scrollState;
  static float split = 185;
  if (tabs(u, "view", {r.x, r.y, 440, 32}, {"Table", "Outline", "Collection", "Empty"}, tab)) {
    sel = -1;
    scrollState = {};
  }
  group(u, {r.x, r.y + 48, r.w, r.h - 48});
  auto x = r.x + split, y = r.y + 62;
  divider(u, "split", {x - 5, y, 10, r.h - 82}, split, 138, r.w * .48f);
  strong(u, {r.x + 18, y, split - 32, 30}, "Inspector");
  u.text({r.x + 18, y + 37, split - 25, 24},
         sel < 0 ? "No selection" : "Row " + std::to_string(sel + 1));
  if (tab == 0)
    u.text({r.x + 18, y + 70, split - 26, 24}, "Drag to reorder", 12, u.theme.muted());
  Rect b{x + 14, y, r.max().x - x - 24, r.h - 84};
  tabs(u, "path", {b.x, b.y, b.w, 29}, {"Home", "Library", "Samples"}, path, true);
  b.y += 42;
  b.h -= 42;
  if (tab == 2)
    collection(u, "tiles", b, {"Photos", "Video", "Music", "Design", "Notes", "Projects"}, sel);
  else if (tab == 3)
    u.text(b, "No items in this folder", 16, u.theme.muted(), true);
  else {
    strong(u, {b.x + 22, b.y, b.w / 2, 24}, "Name", 12, u.theme.muted());
    strong(u, {b.x + b.w * .62f, b.y, b.w / 3, 24}, "Kind", 12, u.theme.muted());
    separator(u, {b.x, b.y + 26, b.w, 1});
    b.y += 33;
    b.h -= 33;
    table(u, "files", b, tab ? tree : list, sel, scrollState, tab == 0);
  }
}
void type(Context &u, Rect r) {
  Rows a(u, r, 7);
  for (int i = 0; i < 5; i++) {
    int sz = std::array<int, 5>{26, 21, 17, 13, 11}[i];
    auto b = a(i, std::to_string(sz) + " pt", 370, 46);
    if (i < 3)
      strong(u, b, "The quick brown fox", sz);
    else
      u.text(b, "The quick brown fox", sz);
  }
  int i = 0;
  auto b = a(5, "Control accents", 325);
  for (auto acc : accents) {
    u.draw->AddCircleFilled({b.x + 12 + 40 * i++, b.y + 12}, 11, rgb(acc.srgb));
  }
  b = a(6, "Semantic colors", 325);
  i = 0;
  for (auto c : {u.theme.ink(), u.theme.muted(), u.theme.face(), u.theme.accent})
    u.fill({b.x + 80 * i++, b.y, 74, 24}, c, 6);
}
} // namespace
void componentPage(Context &u, Rect r, int page, int size, float zoom) {
  switch (page) {
  case 1:
    buttons(u, r, size, zoom);
    break;
  case 2:
    controls(u, r, size);
    break;
  case 3:
    inputs(u, r);
    break;
  case 4:
    menus(u, r);
    break;
  case 5:
    dialogs(u, r);
    break;
  case 6:
    data(u, r);
    break;
  case 7:
    type(u, r);
    break;
  }
}
