#include <SDL3/SDL.h>
#include <windows.h>
#include <dwmapi.h>

// DWM owns the radius, DPI scaling and snap policy. Do not install an HWND
// region or a layered window, both of which prevent DWM corner rounding.
void styleWindowsWindow(SDL_Window *window, bool fullscreen) {
  auto hwnd = static_cast<HWND>(SDL_GetPointerProperty(
      SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
  if (!hwnd)
    return;
  const DWM_WINDOW_CORNER_PREFERENCE preference = fullscreen ? DWMWCP_DONOTROUND : DWMWCP_ROUND;
  const COLORREF border = DWMWA_COLOR_NONE;
  if (SUCCEEDED(DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &preference,
                                      sizeof preference)))
    DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR, &border, sizeof border);
}
