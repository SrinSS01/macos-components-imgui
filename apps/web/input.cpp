// DOM input for the browser showcase. Coordinates enter ImGui in logical points.
#include <emscripten/em_js.h>
#include <imgui.h>
#include <cfloat>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>

namespace {
std::string clipboard;

ImGuiKey keyFor(std::string_view code) {
  if (code.size() == 4 && code.starts_with("Key") && code[3] >= 'A' && code[3] <= 'Z')
    return ImGuiKey(ImGuiKey_A + (code[3] - 'A'));
  if (code.size() == 6 && code.starts_with("Digit") && code[5] >= '0' && code[5] <= '9')
    return ImGuiKey(ImGuiKey_0 + (code[5] - '0'));
  if (code.size() == 7 && code.starts_with("Numpad") && code[6] >= '0' && code[6] <= '9')
    return ImGuiKey(ImGuiKey_Keypad0 + (code[6] - '0'));
  static constexpr std::pair<std::string_view, ImGuiKey> keys[] = {
      {"Tab", ImGuiKey_Tab}, {"Escape", ImGuiKey_Escape}, {"Enter", ImGuiKey_Enter},
      {"Space", ImGuiKey_Space}, {"NumpadEnter", ImGuiKey_KeypadEnter},
      {"Home", ImGuiKey_Home}, {"End", ImGuiKey_End}, {"PageUp", ImGuiKey_PageUp},
      {"PageDown", ImGuiKey_PageDown}, {"Insert", ImGuiKey_Insert},
      {"Backspace", ImGuiKey_Backspace}, {"Delete", ImGuiKey_Delete},
      {"ArrowUp", ImGuiKey_UpArrow}, {"ArrowDown", ImGuiKey_DownArrow},
      {"ArrowLeft", ImGuiKey_LeftArrow}, {"ArrowRight", ImGuiKey_RightArrow},
      {"BracketLeft", ImGuiKey_LeftBracket}, {"BracketRight", ImGuiKey_RightBracket},
      {"ShiftLeft", ImGuiKey_LeftShift}, {"ShiftRight", ImGuiKey_RightShift},
      {"ControlLeft", ImGuiKey_LeftCtrl}, {"ControlRight", ImGuiKey_RightCtrl},
      {"AltLeft", ImGuiKey_LeftAlt}, {"AltRight", ImGuiKey_RightAlt},
      {"MetaLeft", ImGuiKey_LeftSuper}, {"MetaRight", ImGuiKey_RightSuper}};
  for (const auto &[name, key] : keys)
    if (code == name)
      return key;
  return ImGuiKey_None;
}
} // namespace

extern "C" {
EMSCRIPTEN_KEEPALIVE void macuiPointer(int source, float x, float y, int button, int down) {
  auto &io = ImGui::GetIO();
  io.AddMouseSourceEvent(ImGuiMouseSource(source));
  if (button == -2)
    io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
  else
    io.AddMousePosEvent(x * io.DisplaySize.x, y * io.DisplaySize.y);
  if (button >= 0 && button < ImGuiMouseButton_COUNT)
    io.AddMouseButtonEvent(button, down);
}

EMSCRIPTEN_KEEPALIVE void macuiScroll(float x, float y) {
  ImGui::GetIO().AddMouseWheelEvent(x, y);
}

EMSCRIPTEN_KEEPALIVE void macuiFocus(int focus) {
  ImGui::GetIO().AddFocusEvent(focus);
}

EMSCRIPTEN_KEEPALIVE void macuiKey(char *code, int down, int mods) {
  auto &io = ImGui::GetIO();
  io.AddKeyEvent(ImGuiMod_Ctrl, mods & 1);
  io.AddKeyEvent(ImGuiMod_Shift, mods & 2);
  io.AddKeyEvent(ImGuiMod_Alt, mods & 4);
  io.AddKeyEvent(ImGuiMod_Super, mods & 8);
  if (auto key = keyFor(code); key != ImGuiKey_None)
    io.AddKeyEvent(key, down);
  std::free(code);
}

EMSCRIPTEN_KEEPALIVE void macuiText(char *text, int paste) {
  auto &io = ImGui::GetIO();
  if (paste) {
    // Paste is delivered by the browser after keydown. Queue the shortcut
    // here so a field always sees the clipboard from this event.
    clipboard = text;
    const auto mod = io.ConfigMacOSXBehaviors ? ImGuiMod_Super : ImGuiMod_Ctrl;
    io.AddKeyEvent(mod, true);
    io.AddKeyEvent(ImGuiKey_V, true);
    io.AddKeyEvent(ImGuiKey_V, false);
    io.AddKeyEvent(mod, false);
  } else {
    io.AddInputCharactersUTF8(text);
  }
  std::free(text);
}
}

EM_JS_DEPS(macui_input_deps, "$stringToNewUTF8,$UTF8ToString");
EM_JS(int, installInput, (), {
  const canvas = Module.canvas;
  const mac = /Mac|iPhone|iPad|iPod/.test(navigator.platform);
  canvas.tabIndex = 0;
  canvas.style.touchAction = 'none';
  canvas.style.userSelect = 'none';
  // A real editing host receives composed text and places the OS candidate
  // window at the ImGui caret. Only committed characters reach the C++ field.
  const editor = document.createElement('textarea');
  editor.tabIndex = -1;
  editor.setAttribute('aria-label', 'MacUI text entry');
  editor.autocomplete = 'off';
  editor.autocapitalize = 'off';
  editor.spellcheck = false;
  editor.style.cssText = 'position:fixed;opacity:0;pointer-events:none;width:1px;height:1px;padding:0;border:0;font-size:16px';
  document.body.appendChild(editor);
  const owns = node => node === canvas || node === editor;
  const focus = node => node.focus({preventScroll:true});
  Module.macuiIme = (active, x, y) => {
    if (active) {
      const r = canvas.getBoundingClientRect();
      editor.style.left = (r.left + x * r.width) + 'px';
      editor.style.top = (r.top + y * r.height) + 'px';
    }
    if (owns(document.activeElement))
      focus(active ? editor : canvas);
  };
  const pointer = (e, button = -1, down = false) => {
    const r = canvas.getBoundingClientRect();
    if (r.width && r.height)
      _macuiPointer(e.pointerType === 'touch' ? 1 : e.pointerType === 'pen' ? 2 : 0,
                    (e.clientX-r.left)/r.width, (e.clientY-r.top)/r.height, button, down);
  };
  const button = e => [0, 2, 1, 3, 4][e.button] ?? -1;
  canvas.addEventListener('pointerdown', e => {
    if (!e.isPrimary) return;
    e.preventDefault();
    if (!owns(document.activeElement)) focus(canvas);
    canvas.setPointerCapture(e.pointerId);
    pointer(e, button(e), true);
  });
  canvas.addEventListener('pointermove', e => { if (e.isPrimary) pointer(e); });
  canvas.addEventListener('pointerup', e => {
    if (e.isPrimary) pointer(e, button(e), false);
  });
  canvas.addEventListener('pointerleave', e => {
    if (e.isPrimary && !canvas.hasPointerCapture(e.pointerId)) pointer(e, -2);
  });
  canvas.addEventListener('pointercancel', e => {
    if (!e.isPrimary) return;
    for (let i = 0; i < 5; ++i) pointer(e, i, false);
    pointer(e, -2);
  });
  canvas.addEventListener('contextmenu', e => e.preventDefault());
  canvas.addEventListener('wheel', e => {
    if (e.ctrlKey) return;
    e.preventDefault();
    pointer(e);
    const scale = [1/100, 1/3, 1][e.deltaMode];
    _macuiScroll(-e.deltaX * scale, -e.deltaY * scale);
  }, {passive:false});

  const key = e => {
    if (e.isComposing || e.keyCode === 229) return;
    const command = mac ? e.metaKey : e.ctrlKey;
    if (command && e.code === 'KeyV') return;
    const mods = e.ctrlKey | (e.shiftKey << 1) | (e.altKey << 2) | (e.metaKey << 3);
    if (!e.repeat)
      _macuiKey(stringToNewUTF8(e.code), e.type === 'keydown', mods);
    if (e.type !== 'keydown') return;
    // macOS can omit keyup for keys pressed while Command is held.
    if (mac && e.metaKey && !e.repeat && !/^(Meta|Shift|Control|Alt)/.test(e.code))
      _macuiKey(stringToNewUTF8(e.code), false, mods);
    const editing = e.target === editor;
    if (editing && command && ['KeyA','KeyX','KeyC'].includes(e.code) ||
        command && ['BracketLeft','BracketRight'].includes(e.code) ||
        (mac ? e.metaKey && e.ctrlKey : e.ctrlKey && e.altKey) && e.code === 'KeyS' ||
        ['Tab','Enter','NumpadEnter','Backspace','Delete','Home','End','PageDown','PageUp'].includes(e.code) ||
        e.code.startsWith('Arrow') || (!editing && e.code === 'Space'))
      e.preventDefault();
  };
  for (const node of [canvas, editor]) {
    node.addEventListener('keydown', key);
    node.addEventListener('keyup', key);
    node.addEventListener('focus', () => _macuiFocus(true));
    node.addEventListener('blur', e => { if (!owns(e.relatedTarget)) _macuiFocus(false); });
  }
  window.addEventListener('blur', () => _macuiFocus(false));
  window.addEventListener('focus', () => { if (owns(document.activeElement)) _macuiFocus(true); });
  editor.addEventListener('paste', e => {
    e.preventDefault();
    _macuiText(stringToNewUTF8(e.clipboardData.getData('text/plain')), true);
  });
  const commit = () => {
    if (editor.value) _macuiText(stringToNewUTF8(editor.value), false);
    editor.value = "";
  };
  editor.addEventListener('input', e => { if (!e.isComposing) commit(); });
  editor.addEventListener('compositionend', () => queueMicrotask(commit));
  focus(canvas);
  return mac;
});

EM_JS(void, setIme, (int active, float x, float y), {
  Module.macuiIme(active, x, y);
});
EM_JS(void, setCursor, (const char *name), {
  Module.canvas.style.cursor = UTF8ToString(name);
});
EM_JS(void, writeClipboard, (const char *text), {
  const value = UTF8ToString(text);
  const manual = () => window.prompt("Copy this text", value);
  if (navigator.clipboard && navigator.clipboard.writeText)
    navigator.clipboard.writeText(value).catch(manual);
  else
    manual();
});

void initInput() {
  auto &io = ImGui::GetIO();
  io.BackendPlatformName = "macui_dom";
  io.BackendFlags |= ImGuiBackendFlags_HasMouseCursors;
  io.ConfigMacOSXBehaviors = installInput();
  auto &platform = ImGui::GetPlatformIO();
  platform.Platform_GetClipboardTextFn = [](ImGuiContext *) { return clipboard.c_str(); };
  platform.Platform_SetClipboardTextFn = [](ImGuiContext *, const char *text) {
    clipboard = text;
    writeClipboard(text);
  };
  platform.Platform_SetImeDataFn = [](ImGuiContext *, ImGuiViewport *, ImGuiPlatformImeData *ime) {
    const auto size = ImGui::GetIO().DisplaySize;
    if (size.x > 0 && size.y > 0)
      setIme(ime->WantTextInput, ime->InputPos.x / size.x, ime->InputPos.y / size.y);
  };
}

void updateInput() {
  if (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_NoMouseCursorChange)
    return;
  static constexpr const char *cursors[] = {
      "default", "text", "move", "ns-resize", "ew-resize", "nesw-resize",
      "nwse-resize", "pointer", "wait", "progress", "not-allowed"};
  static_assert(sizeof(cursors) / sizeof(*cursors) == ImGuiMouseCursor_COUNT);
  static ImGuiMouseCursor last = ImGuiMouseCursor_COUNT;
  auto cursor = ImGui::GetMouseCursor();
  if (cursor != last) {
    setCursor(cursor == ImGuiMouseCursor_None ? "none" : cursors[cursor]);
    last = cursor;
  }
}
