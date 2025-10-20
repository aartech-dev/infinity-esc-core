#include <cassert>
#include <cmath>
#include <infinity_esc_core/pi.hpp>

// Simple absolute tolerance helper
static inline bool approx_abs(float a, float b, float eps=1e-2f) {
  return std::fabs(a-b) <= eps;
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
  const float dt = 1.0f/10000.0f;

  // Drive to saturation
  for (int i=0; i<3000; ++i) {
    y = ctrl.update(1.0f, 0.0f, dt);
  }
  // Should clamp within bounds
  assert(y <= 1.0001f && y >= -1.0001f);

  // Release to zero and allow generous decay time to unwind integral
  for (int i=0; i<12000; ++i) {
    y = ctrl.update(0.0f, 0.0f, dt);
  }
  // Accept small residual; exact zero is not guaranteed due to discretization
  assert(approx_abs(y, 0.0f, 5e-2f)); // ±0.05 is acceptable here

  return 0;
}
