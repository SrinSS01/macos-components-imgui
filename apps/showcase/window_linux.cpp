#include "window_corners.hpp"
#include <SDL3/SDL.h>
#include <vector>
#ifdef MACUI_XSHAPE
#include <X11/Xlib.h>
#include <X11/extensions/shape.h>
#endif
#ifdef MACUI_WAYLAND_INPUT
#include <wayland-client.h>

// Borrow SDL's connection. Bind the compositor once on a private queue so
// registry discovery cannot dispatch SDL's pending window events.
static wl_compositor *findCompositor(wl_display *display) {
  wl_compositor *result = nullptr;
  auto *queue = wl_display_create_queue(display);
  if (!queue)
    return nullptr;
  auto *registry = wl_display_get_registry(display);
  if (!registry) {
    wl_event_queue_destroy(queue);
    return nullptr;
  }
  wl_proxy_set_queue(reinterpret_cast<wl_proxy *>(registry), queue);
  static const wl_registry_listener listener{
      [](void *data, wl_registry *reg, uint32_t name, const char *type, uint32_t) {
        if (SDL_strcmp(type, wl_compositor_interface.name) == 0)
          *static_cast<wl_compositor **>(data) = static_cast<wl_compositor *>(
              wl_registry_bind(reg, name, &wl_compositor_interface, 1));
      },
      [](void *, wl_registry *, uint32_t) {}};
  wl_registry_add_listener(registry, &listener, &result);
  wl_display_roundtrip_queue(display, queue);
  if (result)
    wl_proxy_set_queue(reinterpret_cast<wl_proxy *>(result), nullptr);
  wl_registry_destroy(registry);
  wl_event_queue_destroy(queue);
  return result;
}
static wl_compositor *compositor;
#endif

void releaseLinuxWindow() {
#ifdef MACUI_WAYLAND_INPUT
  if (compositor)
    wl_compositor_destroy(compositor);
  compositor = nullptr;
#endif
}

// One desktop showcase window. Called only on size, scale or state changes.
static void styleLinuxWindow(SDL_Window *window, int width, int height, int radius) {
  auto props = SDL_GetWindowProperties(window);
#ifdef MACUI_XSHAPE
  auto *display = static_cast<Display *>(
      SDL_GetPointerProperty(props, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr));
  auto xid = Window(SDL_GetNumberProperty(props, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0));
  if (display && xid) {
    int event, error;
    if (!XShapeQueryExtension(display, &event, &error))
      return;
    if (!radius) {
      XShapeCombineMask(display, xid, ShapeBounding, 0, 0, None, ShapeSet);
    } else {
      std::vector<XRectangle> region;
      WindowCorners::bands(width, height, radius, [&](int x, int y, int w, int h) {
        region.push_back({short(x), short(y), static_cast<unsigned short>(w),
                          static_cast<unsigned short>(h)});
      });
      XShapeCombineRectangles(display, xid, ShapeBounding, 0, 0, region.data(),
                              int(region.size()), ShapeSet, YXBanded);
    }
    XFlush(display);
    return;
  }
#endif
#ifdef MACUI_WAYLAND_INPUT
  auto *surface = static_cast<wl_surface *>(
      SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr));
  auto *connection = static_cast<wl_display *>(
      SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr));
  if (!surface || !connection)
    return;
  if (!radius) {
    wl_surface_set_input_region(surface, nullptr);
    return;
  }
  if (!compositor)
    compositor = findCompositor(connection);
  if (compositor) {
    auto *region = wl_compositor_create_region(compositor);
    if (!region)
      return;
    WindowCorners::bands(width, height, radius, [&](int x, int y, int w, int h) {
      wl_region_add(region, x, y, w, h);
    });
    wl_surface_set_input_region(surface, region);
    wl_region_destroy(region);
    // Vulkan presentation commits both the region and the matching buffer.
  }
#endif
}

float updateLinuxWindow(SDL_Window *window, int framebufferWidth) {
  static const char *desktop = SDL_getenv("XDG_CURRENT_DESKTOP");
  static const int radius = WindowCorners::linuxRadius(desktop ? desktop : "");
  static int lastWidth = 0, lastHeight = 0, lastRadius = -1;
  int width, height;
  if (!SDL_GetWindowSize(window, &width, &height) || width <= 0 || height <= 0 ||
      framebufferWidth <= 0)
    return 0;
  auto flags = SDL_GetWindowFlags(window);
  const bool floating = !(flags & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MAXIMIZED));
  const float scale = SDL_GetWindowDisplayScale(window);
  const float pixels = floating ? radius * (scale > 0 ? scale : 1.f) : 0.f;
  // Input regions use surface coordinates even on fractional-scale displays.
  const int logical = int(std::lround(pixels * width / framebufferWidth));
  if (width != lastWidth || height != lastHeight || lastRadius != logical) {
    styleLinuxWindow(window, width, height, logical);
    lastWidth = width;
    lastHeight = height;
    lastRadius = logical;
  }
  return pixels;
}
