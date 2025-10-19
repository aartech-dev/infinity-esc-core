#include "infinity_esc_core/angle_source.hpp"
#include <algorithm>

namespace infinity_esc_core {

  static inline float clamp(float x, float lo, float hi) {
    return std::max(lo, std::min(x, hi));
  }

  OpenLoopAngle::OpenLoopAngle()
  : cfg_{}  // value-init defaults
  {
    reset(0.0f);
  }

  OpenLoopAngle::OpenLoopAngle(const Config& cfg)
  : cfg_(cfg)
  {
    reset(0.0f);
  }

  void OpenLoopAngle::configure(const Config& cfg) {
    cfg_ = cfg;
  }

  void OpenLoopAngle::set_command(float cmd) {
    // Keep command in a sane range; caller may send outside [-1,1]
    cmd_ = clamp(cmd, -1.0f, 1.0f);
  }

  void OpenLoopAngle::reset(float theta_elec_rad) {
    theta_elec_rad_ = theta_elec_rad;
    omega_elec_rad_s_ = 0.0f;
  }

  float OpenLoopAngle::update() {
    // Convert command to electrical angular speed
    omega_elec_rad_s_ = cmd_ * cfg_.max_elec_rad_per_s;

    // Integrate
    theta_elec_rad_ += omega_elec_rad_s_ * cfg_.dt_s;

    // Wrap to [-pi, pi] to keep numbers bounded
    constexpr float PI = 3.14159265358979323846f;
    constexpr float TWO_PI = 2.0f * PI;
    if (theta_elec_rad_ > PI) {
      theta_elec_rad_ -= TWO_PI;
    } else if (theta_elec_rad_ < -PI) {
      theta_elec_rad_ += TWO_PI;
    }

    return theta_elec_rad_;
  }

} // namespace infinity_esc_core
