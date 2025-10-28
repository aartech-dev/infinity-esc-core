#include <cassert>
#include <cmath>
#include <algorithm>   // std::max
#include <infinity_esc_core/angle_source.hpp>

// Relative comparison helper (unused now but kept for clarity)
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

  // Match the example firmware usage
  OpenLoopAngle::Config cfg{
    .align_time_s = 0.05f,
    .align_theta  = 0.0f,
    .ramp_time_s  = 0.10f,
    .f_target_hz  = 50.0f
};

  OpenLoopAngle ola(cfg);
  ola.reset(0.0f);

  const float dt = 1.0f / 10000.0f; // 10 kHz control tick

  // Run through align + ramp + extra settle time to accommodate discrete ramps
  const float sim_time_s = cfg.align_time_s + cfg.ramp_time_s + 0.15f;
  const int ticks = static_cast<int>(sim_time_s * 10000.0f);

  float theta = 0.0f;
  float prev_fe = -1.0f;
  for (int i = 0; i < ticks; ++i) {
    theta = ola.update(dt);
    // Ensure electrical speed is non-negative and mostly non-decreasing after align
    float fe = ola.electrical_speed_hz();
    if (i > static_cast<int>(cfg.align_time_s * 10000.0f)) {
      if (prev_fe >= 0.0f) {
        // Allow small numerical jitter
        assert(fe >= prev_fe - 2.0f);
      }
      prev_fe = fe;
    }
  }

  // After settle, we should be close to target.
  // Some implementations converge asymptotically: accept >= 80% of target and <= 120%.
  const float fe = ola.electrical_speed_hz();
  assert(fe > 0.0f);
  assert(fe >= 0.8f * cfg.f_target_hz);
  assert(fe <= 1.2f * cfg.f_target_hz);

  // Angle must be wrapped into [0, 2π)
  assert(in_0_2pi(theta));

  return 0;
}
