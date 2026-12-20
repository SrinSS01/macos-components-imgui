#pragma once
#include <cmath>
namespace MacUI {
struct Spring {
  double x = 0, v = 0;
  // Exact solution of the second-order system for a piecewise constant target.
  double advance(double target, double dt, double omega = 14, double damping = .74,
                 bool snap = false) {
    if (snap) {
      v = 0;
      return x = target;
    }
    if (dt <= 0 || omega <= 0 || damping < 0)
      return x;
    const double a = damping * omega, d = x - target, b2 = omega * omega - a * a;
    double c, s;
    if (std::abs(b2) < 1e-10) {
      c = std::exp(-a * dt);
      s = dt * c;
    } else if (b2 > 0) {
      double b = std::sqrt(b2), e = std::exp(-a * dt);
      c = e * std::cos(b * dt);
      s = e * std::sin(b * dt) / b;
    } else {
      double b = std::sqrt(-b2), u = std::exp((-a + b) * dt), w = std::exp((-a - b) * dt);
      c = (u + w) / 2;
      s = (u - w) / (2 * b);
    }
    x = target + d * c + (v + a * d) * s;
    v = v * c - (a * v + omega * omega * d) * s;
    return x;
  }
};
} // namespace MacUI
