// Models the UI step in controls.cpp at t=0, without display/capture latency.
#include <initializer_list>
#include <macui/animation.hpp>
#include <cstdio>

int main() {
  constexpr double variable[] = {1.0 / 30, 1.0 / 120, 1.0 / 75, 1.0 / 60, 1.0 / 90};
  for (int fps : {30, 60, 120, 0}) {
    MacUI::Spring spring;
    double t = 0;
    int i = 0;
    while (true) {
      std::printf("%d,%.12f,%.12f,80\n", fps, t, 151 + 18 * spring.x);
      if (t >= 1)
        break;
      double dt = fps ? 1.0 / fps : variable[i++ % 5];
      spring.advance(1, dt, 13.578925f, .724469f);
      t += dt;
    }
  }
}
