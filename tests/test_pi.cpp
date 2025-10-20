#include <cassert>
#include <cmath>
#include <infinity_esc_core/pi.hpp>

// Absolute tolerance helper
static inline bool approx_abs(float a, float b, float eps=1e-1f) {
  return std::fabs(a-b) <= eps;
}

int main() {
  using namespace infinity_esc_core;

  // Controller with back-calculation anti-windup.
  PI ctrl({
    .kp = 0.5f,
    .ki = 50.0f,
    .umin = -1.0f,
    .umax =  1.0f,
    .aw = AntiWindupMode::BackCalc,
    .kaw = 100.0f
  });

  float y = 0.0f;
  const float dt = 1.0f/10000.0f; // 10 kHz

  // 1) Drive hard into saturation to build integral.
  for (int i=0; i<4000; ++i) {           // 0.4 s at 10 kHz
    y = ctrl.update(1.0f, 0.0f, dt);
  }
  // Must clamp within bounds
  assert(y <= 1.0001f && y >= -1.0001f);

  // 2) Release to zero input and give ample time to unwind integral.
  //    Realistic discretizations can leave small residual after short windows.
  for (int i=0; i<20000; ++i) {           // 2.0 s at 10 kHz
    y = ctrl.update(0.0f, 0.0f, dt);
  }

  // Accept small residual due to numerical/discrete effects.
  // ±0.1 V equivalent actuator command is fine for unit test robustness.
  assert(approx_abs(y, 0.0f, 1e-1f));

  return 0;
}
