#include "studio.hpp"
#include <macui/window.hpp>

void windowPage(Context &u, Rect r) {
  static Window frame;
  static FileSelection model;
  static bool active = true, unified = true;
  static std::string outcome = "Choose a sample document";
  static const std::vector<FileItem> files{
      {"projects", "", "Projects", "", true},
      {"photos", "", "Photos", "", true},
      {"notes", "", "Notes", "", true},
      {"plan", "", "Launch plan.pdf", "PDF document"},
      {"draft", "", "Draft.txt", "Plain text"},
      {"hills", "", "Foothills.png", "PNG image"},
      {"meeting", "notes", "Meeting notes.txt", "Plain text"},
      {"archive", "projects", "Archive", "", true},
      {"guide", "projects", "Style guide.pdf", "PDF document"},
      {"sample", "archive", "Sample.md", "Markdown"},
      {"blue", "photos", "Blue hour.jpg", "JPEG image"},
      {"morning", "photos", "Sunrise.jpg", "JPEG image"}};
  std::array<Menu, 3> menus{
      {{"File", {{"Open window", "", 1}, {"Close window", "", 2, false, !frame.visible}}},
       {"View",
        {{"List", "", 3, !model.grid},
         {"Grid", "", 4, model.grid},
         {""},
         {"Unified toolbar", "", 5, unified}}},
       {"Window",
        {{"Minimize", "", 6, false, !frame.visible},
         {"Zoom", "", 7, frame.zoomed, !frame.visible},
         {"Restore", "", 1}}}}};
  int action = menuBar(u, "top", {r.x, r.y, r.w, 22}, menus);
  if (action == 1) {
    frame.visible = true;
    frame.minimized = false;
    frame.zoomed = false;
  }
  if (action == 2)
    frame.visible = false;
  if (action == 3 || action == 4)
    model.grid = action == 4;
  if (action == 5)
    unified = !unified;
  if (action == 6)
    frame.minimized = true;
  if (action == 7) {
    frame.zoomed = !frame.zoomed;
    frame.minimized = false;
  }
  Rect stage{r.x + 12, r.y + 39, r.w - 24, r.h - 111};
  if (!frame.frame.w)
    frame.frame = {16, 9, stage.w - 32, stage.h - 19};
  auto old = u.theme.active;
  u.theme.active = active;
  auto layout = window(u, "sample", stage, frame, "Open a document", unified, {484, 294});
  if (layout.content.w) {
    if (unified) {
      auto box = layout.toolbar;
      if (u.button("done", box, "Done")) {
        frame.visible = false;
        outcome = "Window closed";
      }
    }
    fileChooser(u, "Documents", layout.content, model, files,
                [&](FileAction a, const std::string &key) {
                  if (a == FileAction::Cancel) {
                    outcome = "Selection cancelled";
                    frame.visible = false;
                  } else
                    for (auto &item : files)
                      if (item.key == key) {
                        outcome = "Selected " + item.name;
                        frame.visible = false;
                      }
                });
  } else {
    u.text({stage.x, stage.y + stage.h / 2 - 43, stage.w, 24}, outcome, 14, u.theme.ink(),
           true);
    if (u.button("restore", {stage.x + stage.w / 2 - 74, stage.y + stage.h / 2, 148, 26},
                 frame.minimized ? "Restore window" : "Reopen window", Style::Prominent)) {
      frame.visible = true;
      frame.minimized = false;
    }
  }
  u.theme.active = old;
  float y = r.max().y - 42;
  separator(u, {r.x, y - 11, r.w, 1});
  u.text({r.x, y, r.w - 335, 26}, outcome, 13, u.theme.muted());
  // Let Dear ImGui place the controls relative to the start of the group.
  ImGui::SetCursorScreenPos({r.max().x - 324, y});
  ImGui::BeginGroup();
  u.text(u.next(53, 24), "Active");
  ImGui::SameLine(0, 8);
  u.toggle("Active window", active);
  ImGui::SameLine(0, 28);
  u.text(u.next(99, 24), "Unified toolbar");
  ImGui::SameLine(0, 8);
  u.toggle("Unified toolbar", unified);
  ImGui::EndGroup();
}
