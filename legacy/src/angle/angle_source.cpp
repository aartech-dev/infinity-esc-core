#include <../../include/inf_esc_core/control/angle_source.hpp>
#include <../../include/inf_esc_core/hw/hal_stm32.hpp>

#include <algorithm>
#include <cmath>

namespace core_hal = ::inf_esc_core::hal;

namespace inf_esc_core {

namespace {
constexpr float PI     = 3.14159265358979323846f;
constexpr float TWO_PI = 2.0f * PI;

inline float wrap_0_2pi(float x) {
  x = std::fmod(x, TWO_PI);
  if (x < 0.0f) x += TWO_PI;
  return x;
}
} // namespace

OpenLoopAngle::OpenLoopAngle() = default;

OpenLoopAngle::OpenLoopAngle(const Config& cfg) : cfg_(cfg) {
  align_left_s_ = cfg_.align_time_s;
}

OpenLoopAngle::OpenLoopAngle(float align_time_s, float align_theta,
                             float ramp_time_s, float f_target_hz) {
  cfg_.align_time_s = align_time_s;
  cfg_.align_theta  = align_theta;
  cfg_.ramp_time_s  = ramp_time_s;
  cfg_.f_target_hz  = f_target_hz;
  align_left_s_     = cfg_.align_time_s;
}

void OpenLoopAngle::configure(const Config& cfg) {
  cfg_ = cfg;
  align_left_s_ = cfg_.align_time_s;
}

void OpenLoopAngle::reset(float theta0_rad, float fe0_hz) {
  theta_e_ = wrap_0_2pi(theta0_rad);
  fe_hz_   = fe0_hz;
  align_left_s_ = cfg_.align_time_s;
  last_us_ = core_hal::get_time_us();
}

float OpenLoopAngle::update() {
  std::uint32_t now  = core_hal::get_time_us();
  std::uint32_t prev = last_us_;
  last_us_ = now;

  float dt_s = 0.0f;
  if (now >= prev) {
    dt_s = static_cast<float>(now - prev) * 1e-6f;
  } else {
    // timer wrapped (uint32_t)
    dt_s = static_cast<float>((0xFFFFFFFFu - prev) + 1u + now) * 1e-6f;
  }

  if (dt_s <= 0.0f) dt_s = 0.001f; // 1 ms fallback
  return update(dt_s);
}

float OpenLoopAngle::update(float dt_s) {
  if (dt_s <= 0.0f) {
    return theta_e_;
  }

  // Phase 1: Align hold
  if (align_left_s_ > 0.0f) {
    align_left_s_ -= dt_s;
    if (align_left_s_ <= 0.0f) {
      // snap to align target on exit to avoid drift
      theta_e_ = wrap_0_2pi(cfg_.align_theta);
      fe_hz_   = 0.0f;
      // consume possible overshoot into ramp phase on same call
      const float carry_dt = -align_left_s_; // positive remainder time
      align_left_s_ = 0.0f;
      if (carry_dt > 0.0f) {
        return update(carry_dt); // recurse with remaining dt
      }
    } else {
      // while aligning, keep angle fixed and speed zero
      theta_e_ = wrap_0_2pi(cfg_.align_theta);
      fe_hz_   = 0.0f;
      return theta_e_;
    }
  }

  // Phase 2: Ramp towards target frequency
  if (cfg_.ramp_time_s > 0.0f) {
    const float alpha = std::clamp(dt_s / cfg_.ramp_time_s, 0.0f, 1.0f);
    fe_hz_ = fe_hz_ + (cfg_.f_target_hz - fe_hz_) * alpha;
  } else {
    fe_hz_ = cfg_.f_target_hz;
  }

  // Integrate angle: dθ = 2π * f * dt
  theta_e_ = wrap_0_2pi(theta_e_ + (2.0f * PI) * fe_hz_ * dt_s);
  return theta_e_;
}

} // namespace inf_esc_core
