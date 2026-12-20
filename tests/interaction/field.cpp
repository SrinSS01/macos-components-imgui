#include <macui/field.hpp>
using namespace MacUI;
int main() {
  ImGui::CreateContext();
  auto &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.DisplaySize = {400, 300};
  io.DeltaTime = 1.f / 60;
  io.Fonts->AddFontDefault();
  io.Fonts->Build();
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  Context ctx;
  std::string value;
  double now = 0;
  auto frame = [&](Field kind = Field::Text) {
    ImGui::NewFrame();
    ctx.begin(now += io.DeltaTime);
    field(ctx, "probe", {30, 30, 160, 24}, value, kind);
    ctx.end();
    ImGui::Render();
  };
  io.AddMousePosEvent(40, 40);
  frame();
  io.AddMouseButtonEvent(0, true);
  frame();
  io.AddMouseButtonEvent(0, false);
  frame();
  io.AddInputCharactersUTF8("hé");
  frame();
  if (value != "hé")
    return 1;
  io.AddKeyEvent(ImGuiKey_LeftArrow, true);
  frame();
  io.AddKeyEvent(ImGuiKey_LeftArrow, false);
  frame();
  io.AddInputCharactersUTF8("i");
  frame();
  if (value != "hié")
    return 2;
  io.AddKeyEvent(ImGuiKey_Delete, true);
  frame();
  io.AddKeyEvent(ImGuiKey_Delete, false);
  frame();
  if (value != "hi")
    return 3;
  frame(Field::Secure);
  if (!ctx.semantics.back().value.empty())
    return 4;
  value.clear();
  io.AddInputCharactersUTF8("-1ab.5");
  frame(Field::Numeric);
  if (value != "-1.5")
    return 5;
  auto press = [&](ImGuiKey key, ImGuiKey modifier = ImGuiKey_None) {
    if (modifier)
      io.AddKeyEvent(modifier, true);
    io.AddKeyEvent(key, true);
    frame(Field::Multiline);
    io.AddKeyEvent(key, false);
    if (modifier)
      io.AddKeyEvent(modifier, false);
    frame(Field::Multiline);
  };
  // Drive the platform modifier through AddKeyEvent, including ImGui's
  // Command/Ctrl exchange on macOS. Inspect outcomes through the bound string.
  const auto command = io.ConfigMacOSXBehaviors ? ImGuiMod_Super : ImGuiMod_Ctrl;
  value = "longer\nx\nlonger";
  press(ImGuiKey_UpArrow, command);
  press(ImGuiKey_End);
  press(ImGuiKey_DownArrow);
  press(ImGuiKey_DownArrow);
  io.AddInputCharactersUTF8("!");
  frame(Field::Multiline);
  if (value != "longer\nx\nlonger!")
    return 7;
  press(ImGuiKey_UpArrow);
  press(ImGuiKey_UpArrow);
  press(ImGuiKey_UpArrow);
  io.AddInputCharactersUTF8("^");
  frame(Field::Multiline);
  if (value != "^longer\nx\nlonger!")
    return 8;
  press(ImGuiKey_DownArrow, command);
  press(ImGuiKey_Backspace, command);
  if (value != "^longer\nx\n")
    return 9;
  io.AddInputCharactersUTF8("one café");
  frame(Field::Multiline);
  press(ImGuiKey_Backspace, ImGuiMod_Alt);
  if (value != "^longer\nx\none ")
    return 10;
  press(ImGuiKey_Home);
  press(ImGuiKey_Delete, ImGuiMod_Alt);
  if (value != "^longer\nx\n ")
    return 11;
  press(ImGuiKey_UpArrow, command);
  press(ImGuiKey_RightArrow, ImGuiMod_Shift);
  press(ImGuiKey_Delete, ImGuiMod_Alt);
  if (value != "longer\nx\n ")
    return 12;
  value = "-1.5";
  io.AddMousePosEvent(280, 140);
  frame();
  io.AddMouseButtonEvent(0, true);
  frame();
  io.AddMouseButtonEvent(0, false);
  frame();
  io.AddInputCharactersUTF8("lost");
  frame();
  if (value != "-1.5")
    return 6;
  ImGui::DestroyContext();
}
