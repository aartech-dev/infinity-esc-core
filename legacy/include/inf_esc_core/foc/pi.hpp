#pragma once
/**
 * @file pi.hpp
 * @brief Generic PI controller with anti-windup (clamping or back-calculation).
 */

#include <cstdint>
#include <cfloat>
#include <cmath>
#include <algorithm>

namespace inf_esc_core {

enum class AntiWindupMode : uint8_t {
  None = 0,       ///< No anti-windup; integrator can wind up against limits.
  Clamp,          ///< Clamp: freeze integrator when output is saturated and drives further into saturation.
  BackCalc        ///< Back-calculation: integrate (u_unsat - u_sat) * kaw into integrator.
};

struct PIConfig {
  float kp = 0.0f;      ///< Proportional gain
  float ki = 0.0f;      ///< Integral gain (per second)
  float umin = -1.0f;   ///< Output lower limit
  float umax =  1.0f;   ///< Output upper limit
  AntiWindupMode aw = AntiWindupMode::Clamp;
  float kaw = 0.0f;     ///< Back-calculation gain (only used if aw == BackCalc). Typical ~ 1/Tr
};

struct PIState {
  float integ = 0.0f;   ///< Integrator state
  float last_u = 0.0f;  ///< Last saturated output
};

class PI {
public:
  PI() = default;
  explicit PI(const PIConfig& cfg) : cfg_(cfg) {}

  /** Set/replace the configuration (keeps integrator unless reset()). */
  void configure(const PIConfig& cfg) { cfg_ = cfg; sanitize_(); }

  /** Reset integrator and output memory. */
  void reset(float integ = 0.0f) {
    st_.integ = integ;
    st_.last_u = 0.0f;
  }

  /** Direct error update: e = r - y is supplied by the caller. */
  float update_error(float e, float dt_s) {
    if (!finite_(e) || dt_s <= 0.0f || !finite_(dt_s)) return st_.last_u;

    // Unsaturated control
    const float up = cfg_.kp * e;
    const float ui = st_.integ;
    float u_unsat = up + ui;

    // Saturation
    float u_sat = std::clamp(u_unsat, cfg_.umin, cfg_.umax);

    // Anti-windup
    switch (cfg_.aw) {
      case AntiWindupMode::None:
        st_.integ += cfg_.ki * e * dt_s;
        break;

      case AntiWindupMode::Clamp: {
        const bool sat_hi = (u_unsat > cfg_.umax);
        const bool sat_lo = (u_unsat < cfg_.umin);
        // If saturated and proportional is still pushing towards saturation -> freeze integrator
        const bool pushing_hi = (sat_hi && e > 0.0f);
        const bool pushing_lo = (sat_lo && e < 0.0f);
        if (!(pushing_hi || pushing_lo)) {
          st_.integ += cfg_.ki * e * dt_s;
        }
        break;
      }

      case AntiWindupMode::BackCalc: {
        // Back-calc term drives integrator to reduce (u_unsat - u_sat).
        const float bc = cfg_.kaw * (u_sat - u_unsat);
        st_.integ += (cfg_.ki * e + bc) * dt_s;
        break;
      }
    }

    // Soft clamp integrator to avoid numeric blowup (based on output limits)
    const float integ_abs_limit = 2.0f * std::max(std::fabs(cfg_.umin), std::fabs(cfg_.umax));
    st_.integ = std::clamp(st_.integ, -integ_abs_limit, integ_abs_limit);

    // Recompute saturated output with an updated integrator (optional; keeps behavior consistent)
    u_unsat = up + st_.integ;
    u_sat   = std::clamp(u_unsat, cfg_.umin, cfg_.umax);

    st_.last_u = u_sat;
    return u_sat;
  }

  /** Measurement-based update: r is a reference setpoint, y is a measured value. */
  float update(float r, float y, float dt_s) {
    const float e = r - y;
    return update_error(e, dt_s);
  }

  const PIConfig& config() const { return cfg_; }
  const PIState&  state()  const { return st_;  }

private:
  void sanitize_() {
    if (cfg_.umin > cfg_.umax) std::swap(cfg_.umin, cfg_.umax);
    if (!finite_(cfg_.kp)) cfg_.kp = 0.0f;
    if (!finite_(cfg_.ki)) cfg_.ki = 0.0f;
    if (!finite_(cfg_.kaw)) cfg_.kaw = 0.0f;
  }

  static inline bool finite_(float x) {
    return std::isfinite(x);
  }

  PIConfig cfg_{};
  PIState  st_{};
};

} // namespace inf_esc_core
