#pragma once
/**
 * @file limiters.hpp
 * @brief Slew-rate limiting utilities for torque/current references + startup ramps.
 *
 * This module provides:
 *  - SlewLimiter: asymmetric up/down rate limiter with stateful output.
 *  - limit_slew(): stateless helper to limit a step by a rate/dt.
 *  - SoftStartRamp: time-based ramp generator (linear/exponential).
 */

#include <cstdint>
#include <cmath>
#include <algorithm>

namespace infinity_esc_core {

// ----------------------------------------------------------------------------
// Stateless helper
// ----------------------------------------------------------------------------
/**
 * Limit the change from prev -> target by max rates (per second).
 * @param target     Desired target value.
 * @param prev       Previous output value.
 * @param rate_up    Max positive slope (units per second).
 * @param rate_down  Max negative slope magnitude (units per second).
 * @param dt_s       Timestep [s].
 * @return           New limited value.
 */
inline float limit_slew(float target, float prev, float rate_up, float rate_down, float dt_s)
{
  if (dt_s <= 0.0f) return prev;
  const float delta = target - prev;
  const float max_up   = std::max(0.0f, rate_up)   * dt_s;
  const float max_down = std::max(0.0f, rate_down) * dt_s;

  if (delta >  max_up)   return prev + max_up;
  if (delta < -max_down) return prev - max_down;
  return target; // within allowed band
}

// ----------------------------------------------------------------------------
// Stateful asymmetric slew limiter
// ----------------------------------------------------------------------------
class SlewLimiter {
public:
  SlewLimiter() = default;
  SlewLimiter(float rate_up_per_s, float rate_down_per_s, float y0 = 0.0f)
  : rate_up_(std::max(0.0f, rate_up_per_s)),
    rate_dn_(std::max(0.0f, rate_down_per_s)),
    y_(y0) {}

  void configure(float rate_up_per_s, float rate_down_per_s) {
    rate_up_ = std::max(0.0f, rate_up_per_s);
    rate_dn_ = std::max(0.0f, rate_down_per_s);
  }

  void reset(float y0 = 0.0f) { y_ = y0; }

  /**
   * Update to track target subject to asymmetric rates.
   * @param target   Desired target
   * @param dt_s     Timestep [s]
   * @return         New output y
   */
  float update(float target, float dt_s) {
    y_ = limit_slew(target, y_, rate_up_, rate_dn_, dt_s);
    return y_;
  }

  float value() const { return y_; }
  float rate_up() const { return rate_up_; }
  float rate_down() const { return rate_dn_; }

private:
  float rate_up_ = 0.0f;
  float rate_dn_ = 0.0f;
  float y_       = 0.0f;
};

// ----------------------------------------------------------------------------
// Startup ramp generator
// ----------------------------------------------------------------------------
enum class RampMode : uint8_t {
  Linear = 0,     ///< Linear interpolation 0->target over duration
  Exponential     ///< First-order rise y(t) = target*(1-exp(-t/tau))
};

class SoftStartRamp {
public:
  SoftStartRamp() = default;

  /**
   * Configure ramp shape.
   * @param mode          Linear or Exponential.
   * @param duration_s    For Linear: total time 0->target.
   * @param tau_s         For Exponential: time constant (ignored if Linear).
   */
  void configure(RampMode mode, float duration_s, float tau_s = 0.2f) {
    mode_ = mode;
    dur_s_ = std::max(1e-6f, duration_s);
    tau_s_ = std::max(1e-6f, tau_s);
  }

  /** Begin a new ramp from current y to 'target'. Resets internal time. */
  void start(float target, float y_start = 0.0f) {
    target_ = target;
    y_ = y_start;
    t_ = 0.0f;
    active_ = true;
  }

  /** Abort ramp and hold current value. */
  void stop() { active_ = false; }

  /** True while ramp is active. */
  bool active() const { return active_; }

  /**
   * Step ramp forward by dt_s.
   * @return Current y after stepping.
   */
  float update(float dt_s) {
    if (!active_) return y_;
    t_ += std::max(0.0f, dt_s);

    if (mode_ == RampMode::Linear) {
      const float k = std::min(1.0f, t_ / dur_s_);
      y_ = y0_* (1.0f - k) + target_ * k;
      if (k >= 1.0f) active_ = false;
    } else {
      // Exponential approach to target with time constant tau
      const float alpha = 1.0f - std::exp(-dt_s / tau_s_);
      y_ += (target_ - y_) * alpha;
      // Consider done when within small epsilon
      if (std::fabs(target_ - y_) < 1e-4f) active_ = false;
    }
    return y_;
  }

  /** Set the "start" value used on next Linear update step. */
  void set_start_reference(float y0) { y0_ = y0; }

  float value()  const { return y_; }
  float target() const { return target_; }

private:
  RampMode mode_ = RampMode::Linear;
  float dur_s_   = 0.5f;
  float tau_s_   = 0.2f;

  float t_       = 0.0f;
  float y_       = 0.0f;
  float y0_      = 0.0f;
  float target_  = 0.0f;
  bool  active_  = false;
};

} // namespace infinity_esc_core
