#include <cassert>
#include <cmath>
#include <infinity_esc_core/angle_source.hpp>

static inline bool approx(float a, float b, float eps=1e-4f) {
  return std::fabs(a-b) <= eps * (1.0f + std::max(std::fabs(a), std::fabs(b)));
}

int main() {
  using namespace infinity_esc_core;

  // Construct with config (align + ramp)
  OpenLoopAngle::Config cfg {
    .align_time_s = 0.05f,
    .align_theta  = 0.0f,
    .ramp_time_s  = 0.10f,
    .f_target_hz  = 50.0f
  };
  OpenLoopAngle ola(cfg);
  ola.reset(0.0f);

  float dt = 1.0f / 10000.0f; // 10 kHz
  float theta = 0.0f;
  for (int i=0;i< (int)((cfg.align_time_s + cfg.ramp_time_s) * 10000.0f); ++i) {
    theta = ola.update(dt);
  }

  // After ramp, electrical speed should be about target
  const float fe = ola.electrical_speed_hz();
  assert(approx(fe, cfg.f_target_hz, 0.05f)); // within 5%

  // Angle must be wrapped to [0, 2pi)
  assert(theta >= 0.0f);
  assert(theta <  2.0f * 3.14159265f);

  return 0;
}
