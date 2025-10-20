#include <cassert>
#include <cmath>
#include <infinity_esc_core/pi.hpp>

// Basic PI controller behaviour: tracking, anti-windup boundaries and clamping.
static inline bool approx(float a, float b, float eps=1e-4f) {
  return std::fabs(a-b) <= eps * (1.0f + std::max(std::fabs(a), std::fabs(b)));
}

int main() {
  using namespace infinity_esc_core;

  PI ctrl({
    .kp = 0.5f,
    .ki = 50.0f,
    .umin = -1.0f,
    .umax =  1.0f,
    .aw = AntiWindupMode::BackCalc,
    .kaw = 100.0f
  });

  float y = 0.0f;
  float dt = 1.0f/10000.0f;

  // Step response towards u = 1.0 clamped
  for (int i=0; i<2000; ++i) {
    y = ctrl.update(1.0f, 0.0f, dt);
  }
  assert(y <= 1.0001f && y >= -1.0001f);

  // Return to zero reference: output should decay towards 0 without windup
  for (int i=0; i<2000; ++i) {
    y = ctrl.update(0.0f, 0.0f, dt);
  }
  assert(approx(y, 0.0f, 1e-2f));

  return 0;
}
