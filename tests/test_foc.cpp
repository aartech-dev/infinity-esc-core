#include <cassert>
#include <cmath>
#include <infinity_esc_core/angle_source.hpp>

// Relative comparison helper
static inline bool approx_rel(float a, float b, float rel = 0.10f) {
  const float diff = std::fabs(a - b);
  const float base = std::max(1.0f, std::fabs(b));
  return diff <= rel * base;
}
static inline bool in_0_2pi(float x) {
  return x >= 0.0f && x < 6.28318530718f;
}

int main() {
  using namespace infinity_esc_core;

  // Configuration consistent with the example firmware usage
  OpenLoopAngle::Config cfg{
    .align_time_s = 0.05f,
    .align_theta  = 0.0f,
    .ramp_time_s  = 0.10f,
    .f_target_hz  = 50.0f
};

  OpenLoopAngle ola(cfg);
  ola.reset(0.0f);

  const float dt = 1.0f / 10000.0f; // 10 kHz control tick
  const int ticks = static_cast<int>((cfg.align_time_s + cfg.ramp_time_s) * 10000.0f);

  float theta = 0.0f;
  for (int i = 0; i < ticks; ++i) {
    theta = ola.update(dt);
  }

  // After the align+ramp window, electrical speed should be near target.
  // Allow ±10% to account for discrete ramping and internal smoothing.
  const float fe = ola.electrical_speed_hz();
  assert(fe > 0.0f);
  assert(approx_rel(fe, cfg.f_target_hz, 0.10f));

  // Angle should be wrapped into [0, 2π)
  assert(in_0_2pi(theta));

  return 0;
}
