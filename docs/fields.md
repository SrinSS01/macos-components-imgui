# Editing text

Call [field](../include/macui/field.hpp) inside the frame with a stable ID. Keep the string alive across frames. The return value indicates an edit to the string. For numeric input, parse before committing it to the model because a sign or decimal point on its own can be an intermediate edit.

```cpp
if (MacUI::field(ui, "filter", {20, 20, 200, 24}, query,
                 MacUI::Field::Search, "Search")) {
    refreshResults(query);
}
```

## Editing rules

The field uses ImGui's modifier mapping. Command maps to the logical Ctrl modifier with macOS behavior enabled. With the other default mapping use Ctrl for Command and Alt for Option.

| Input | Action |
|---|---|
| Left or Right | Move by one UTF-8 code point or collapse a selection |
| Option + Left or Right | Move over a run of non-whitespace characters |
| Command + Left or Right | Move to the current line boundary |
| Up or Down | Preserve a preferred horizontal position through shorter lines. At the top or bottom move to the document boundary. |
| Command + Up or Down | Move to the document boundary |
| Shift with navigation | Extend the selection |
| Backspace or Delete | Remove the selection, otherwise remove backward or forward using the horizontal movement rules, including modifiers |
| Command + A, C, X, V | Select all, copy, cut or paste. Secure mode suppresses copy and cut. |
| Return | Insert a line break in the multiline editor or end single-line editing |
| Escape | End editing and retain changes |

The [event tests](../tests/interaction/field.cpp) exercise UTF-8 edits, numeric filtering, secure semantic output, focus loss, ragged lines, document navigation and modified deletion. They inject ImGui events in memory. Run `ctest --test-dir build -R field --output-on-failure` after building.

These keyboard policies are provisional. Static field captures on 25F84 supply layout evidence only. Native behavior with punctuation, combining marks, emoji, keyboard layouts and composition remains unverified. Word movement uses byte whitespace boundaries. The library exposes the insertion position and consumes committed input from the backend. It does not draw preedit text, perform Unicode grapheme segmentation or provide undo history. Secure fields retain the caller's plaintext in memory.
