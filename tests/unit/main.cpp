#include <initializer_list>
#include <macui/animation.hpp>
#include <cstdio>
int main() {
  for (double z : {.74, 1., 1.2})
    for (int fps : {30, 60, 120, 173}) {
      MacUI::Spring a, b;
      a.advance(1, 1, 14, z);
      for (int i = 0; i < fps; i++)
        b.advance(1, 1. / fps, 14, z);
      if (std::abs(a.x - b.x) > 1e-10 || std::abs(a.v - b.v) > 1e-10)
        return 1;
      double v = b.v;
      b.advance(0, 0);
      if (b.v != v)
        return 2;
      if (b.advance(0, .03, 14, z, true) != 0 || b.v != 0)
        return 3;
    }
}
