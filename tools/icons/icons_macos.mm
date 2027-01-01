#import <AppKit/AppKit.h>
#import <CoreText/CoreText.h>
#include "icons_native.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

bool renderNativeIcon(const std::string &source, const std::string &key, int weight,
                      unsigned char *rgba, int side, bool &tintable) {
  // The point size affects optical geometry. Choose it independently of
  // framebuffer resolution, then resolve the same 2x reference for both views.
  constexpr int points = 94, master = points * 2;
  if (side <= 0)
    return false;
  @autoreleasepool {
    NSString *name = [NSString stringWithUTF8String:key.c_str()];
    NSImage *image = nil;
    if (source == "sf") {
      if (@available(macOS 11, *)) {
        auto symbol = [NSImage imageWithSystemSymbolName:name accessibilityDescription:nil];
        if (!symbol)
          return false;
        const NSFontWeight weights[]{NSFontWeightLight, NSFontWeightRegular, NSFontWeightMedium,
                                     NSFontWeightSemibold, NSFontWeightBold};
        auto config = [NSImageSymbolConfiguration
            configurationWithPointSize:points
                                weight:weights[std::clamp(weight, 0, 4)]
                                 scale:NSImageSymbolScaleMedium];
        if (@available(macOS 13, *))
          config = [config
              configurationByApplyingConfiguration:[NSImageSymbolConfiguration
                                                       configurationPreferringMonochrome]];
        image = [symbol imageWithSymbolConfiguration:config];
      }
    } else if (source == "char" && name.length == 1) {
      // Reject missing glyphs instead of treating a fallback box as a preview.
      NSFont *base = [NSFont systemFontOfSize:points * .75];
      CTFontRef font = CTFontCreateForString((__bridge CTFontRef)base,
                                             (__bridge CFStringRef)name, CFRangeMake(0, 1));
      if (!font)
        return false;
      UniChar code = [name characterAtIndex:0];
      CGGlyph glyph;
      bool found = CTFontGetGlyphsForCharacters(font, &code, &glyph, 1);
      NSFont *face = CFBridgingRelease(font);
      if (!found)
        return false;
      NSDictionary *attributes = @{NSFontAttributeName : face};
      NSSize size = [name sizeWithAttributes:attributes];
      image = [NSImage imageWithSize:size
                             flipped:NO
                      drawingHandler:^BOOL(NSRect bounds) {
                        [name drawAtPoint:bounds.origin withAttributes:attributes];
                        return YES;
                      }];
    } else if (source == "appkit") {
      image = [NSImage imageNamed:name];
    } else if (source == "app") {
      if ([NSFileManager.defaultManager fileExistsAtPath:name])
        image = [NSWorkspace.sharedWorkspace iconForFile:name.stringByResolvingSymlinksInPath];
    } else if (source == "type" && [name.lastPathComponent isEqualToString:name]) {
      NSString *root = @"/System/Library/CoreServices/CoreTypes.bundle/Contents/Resources";
      image =
          [[NSImage alloc] initWithContentsOfFile:[root stringByAppendingPathComponent:name]];
    }
    if (!image || image.size.width <= 0 || image.size.height <= 0)
      return false;
    tintable = image.isTemplate || source == "sf" || source == "char";
    std::vector<unsigned char> buffer(master * master * 4);
    auto space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto bitmap = CGBitmapContextCreate(buffer.data(), master, master, 8, 4 * master, space,
                                        kCGImageAlphaPremultipliedLast |
                                            CGBitmapInfo(kCGBitmapByteOrder32Big));
    CGColorSpaceRelease(space);
    if (!bitmap)
      return false;
    const auto scale = (master - 8.) / std::max(image.size.width, image.size.height);
    auto w = image.size.width * scale, h = image.size.height * scale;
    CGContextTranslateCTM(bitmap, (master - w) * .5, (master - h) * .5);
    CGContextScaleCTM(bitmap, scale, scale);
    [NSGraphicsContext saveGraphicsState];
    NSGraphicsContext.currentContext = [NSGraphicsContext graphicsContextWithCGContext:bitmap
                                                                               flipped:NO];
    [image drawAtPoint:NSZeroPoint
              fromRect:NSZeroRect
             operation:NSCompositingOperationCopy
              fraction:1];
    [NSGraphicsContext restoreGraphicsState];
    // Filter premultiplied samples before converting to ImGui's straight
    // alpha. Interpolation in the atlas alone aliases fine strokes at 1x.
    CGImageRef snapshot = CGBitmapContextCreateImage(bitmap);
    CGContextRelease(bitmap);
    if (!snapshot)
      return false;
    auto target = CGBitmapContextCreate(rgba, side, side, 8, 4 * side,
                                       CGImageGetColorSpace(snapshot),
                                       kCGImageAlphaPremultipliedLast |
                                           CGBitmapInfo(kCGBitmapByteOrder32Big));
    if (!target) {
      CGImageRelease(snapshot);
      return false;
    }
    CGContextSetBlendMode(target, kCGBlendModeCopy);
    CGContextSetInterpolationQuality(target, kCGInterpolationHigh);
    CGContextDrawImage(target, CGRectMake(0, 0, side, side), snapshot);
    CGContextRelease(target);
    CGImageRelease(snapshot);
    bool visible = false;
    for (int i = 0; i < side * side * 4; i += 4) {
      int alpha = rgba[i + 3];
      visible |= alpha != 0;
      for (int c = 0; c < 3; ++c)
        rgba[i + c] = tintable
                          ? 255
                          : std::min(255, (rgba[i + c] * 255 + alpha / 2) / std::max(1, alpha));
    }
    return visible;
  }
}
