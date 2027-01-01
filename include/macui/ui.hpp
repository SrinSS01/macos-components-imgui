#pragma once
#include "glass.hpp"
#include "animation.hpp"
#include <imgui.h>
#include <string>
#include <vector>
#include <unordered_map>
namespace MacUI {
using Color = ImU32;
constexpr Color rgb(unsigned v, unsigned a = 255) {
  return IM_COL32((v >> 16) & 255, (v >> 8) & 255, v & 255, a);
}
struct Rect {
  float x, y, w, h;
  ImVec2 min() const { return {x, y}; }
  ImVec2 max() const { return {x + w, y + h}; }
  // Translate a local rectangle without changing its size or clipping it.
  Rect relative(Rect child) const { return {x + child.x, y + child.y, child.w, child.h}; }
  Rect inset(float i) const { return {x + i, y + i, w - 2 * i, h - 2 * i}; }
};
struct Theme {
  bool active = true, dark = false, contrast = false, reduceMotion = false, opaque = false;
  float size = 1;
  Color accent = rgb(0xf74f9e);
  Color ink() const { return dark ? rgb(0xe0e0e0) : rgb(0x222222); }
  Color muted() const { return dark ? rgb(0xaaaaae) : rgb(0x69696e); }
  Color face() const { return dark ? rgb(0x333333) : rgb(0xdcdcdc); }
};
enum class ControlSize { Mini, Small, Regular, Large, ExtraLarge };
enum class Style { Standard, Prominent, Destructive, Borderless, Circular };
struct Element {
  std::string role, name, value;
  Rect bounds;
  bool focused, disabled;
};
struct Hit {
  bool clicked, over, down, focus;
  ImGuiID id;
};
struct Context {
  Theme theme;
  ImDrawList *draw = nullptr;
  ImDrawCallback glassCallback = nullptr;
  std::vector<Element> semantics;
  double time = 0, delta = 0;
  float baseline = 0;
  bool disabled = false;
  void begin(double seconds, ImDrawCallback glass = nullptr);
  // Attach to a visible ImGui window or child. The host still owns Begin/End.
  void beginInWindow(ImDrawCallback glass = nullptr);
  void end();
  // local() is relative to the cursor at attachment. next() reserves a slot
  // at the live ImGui cursor. Width 0 fills, negative leaves a right margin.
  Rect local(Rect r) const { return {origin.x + r.x, origin.y + r.y, r.w, r.h}; }
  Rect next(float width, float height);
  void text(const std::string &label, float size = 13, Color color = 0);
  bool button(const char *id, const std::string &label, Style = Style::Standard);
  bool toggle(const char *id, bool &value) { return toggle(id, next(54, 24), value); }
  Hit hit(const char *id, Rect, const char *role = "button", const char *label = nullptr);
  float animate(ImGuiID id, float target, float omega = 14, float damping = .74f,
                bool stopAtTarget = false);
  void fill(Rect, Color, float radius = 0);
  void outline(Rect, Color, float radius = 0, float weight = 1);
  void text(Rect, const std::string &, float size = 13, Color col = 0, bool center = false,
            float offset = 0, bool systemKerning = false);
  void glass(Glass);
  // Register raw pointer regions in paint order. Call every frame, even
  // without an event. hit() already does this for standard controls.
  bool pointerAvailable(const char *id);
  // Associate a hit registered before its own glass with the foreground.
  void onGlass(ImGuiID id);
  // For custom opaque fallbacks. glass() registers its own barrier.
  void glassBarrier(Glass, bool fallback = true);
  bool button(const char *, Rect, const std::string &, Style = Style::Standard);
  bool toggle(const char *, Rect, bool &, ControlSize = ControlSize::Regular);
  bool menu(const char *, Rect, const std::vector<std::string> &, int &);
  // Legacy preferred body rectangle, or a control to point at and desired body size.
  void popover(Rect, const std::string &);
  void popover(Rect anchor, ImVec2 size, const std::string &title);
  void checker(Rect, float cell = 16);

private:
  void startFrame(double seconds, ImDrawCallback glass);
  void advanceInput(bool consecutive);
  struct Target {
    ImGuiID window;
    std::size_t layer;
  };
  struct Surface {
    ImGuiID window;
    ImVec2 lo, hi;
    Glass shape;
    bool fallback;
  };
  std::vector<Surface> surfaces;
  std::unordered_map<ImGuiID, Target> targets, previous;
  std::unordered_map<ImGuiID, std::size_t> front;
  int frame = -1;
  bool attached = false;
  ImVec2 origin{};
  ImDrawList *layoutDraw = nullptr;
  struct Motion {
    Spring spring;
    int seen;
  };
  std::unordered_map<ImGuiID, Motion> motions;
  int generation = 0;
};
} // namespace MacUI
