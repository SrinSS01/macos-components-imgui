#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#include <SDL3/SDL.h>

// Clip the entire Vulkan view at the native window boundary. Keep the
// swapchain rectangular so resizing, captures and widget coordinates agree.
void styleMacWindow(SDL_Window *window, bool rounded, bool dark) {
  @autoreleasepool {
    auto properties = SDL_GetWindowProperties(window);
    NSWindow *native = (__bridge NSWindow *)SDL_GetPointerProperty(
        properties, SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
    if (!native.contentView) {
      SDL_Log("No Cocoa content view for showcase window");
      return;
    }

    native.opaque = NO;
    native.backgroundColor = NSColor.clearColor;
    native.hasShadow = YES;
    native.contentView.wantsLayer = YES;
    CALayer *layer = native.contentView.layer;
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    if (@available(macOS 10.15, *))
      layer.cornerCurve = kCACornerCurveContinuous;
    layer.cornerRadius = rounded ? 26 : 0;
    layer.masksToBounds = YES;
    layer.borderWidth = rounded ? 1 : 0;
    layer.borderColor = [NSColor colorWithWhite:dark ? 1 : 0
                                          alpha:(dark ? 30 : 28) / 255.0].CGColor;
    [CATransaction commit];
    [native invalidateShadow];
  }
}
