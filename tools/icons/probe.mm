// Reference-only rasterization. No images leave memory.
#import <AppKit/AppKit.h>
#include "icons_native.hpp"
#include <iostream>

int main() {
  @autoreleasepool {
    [NSApplication sharedApplication];
    std::string source, name;
    while (std::getline(std::cin, source, '\t') && std::getline(std::cin, name)) {
      @autoreleasepool {
        unsigned char rgba[94 * 94 * 4];
        bool tintable;
        for (int size : {32, 94})
          if (!renderNativeIcon(source, name, 1, rgba, size, tintable))
            std::cout << source << '\t' << name << '\t' << size << '\n';
      }
    }
  }
}
