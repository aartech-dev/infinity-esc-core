#pragma once
#include <cstdint>
#include <cmath>
#include <algorithm>

// Prefer standard math constants if available; otherwise use portable fallbacks.
#if __has_include(<numbers>) && defined(__cpp_lib_math_constants)
  #include <numbers>
  namespace infinity_esc_core::_consts {
    // Mathematical constants (float precision)
    inline constexpr float PI     = std::numbers::pi_v<float>;
    inline constexpr float TWO_PI = std::numbers::pi_v<float> * 2.0f;
  }
#else
  namespace infinity_esc_core::_consts {
    // Mathematical constants (float precision, portable fallback)
    inline constexpr float PI     = 3.14159265358979323846f;
    inline constexpr float TWO_PI = 6.28318530717958647692f;
  }
#endif

namespace infinity_esc_core {

/**
 * Simple voltage-model based sensorless observer with a phase-locked loop (PLL).
 * Tracks electrical angle theta_e [rad] and electrical speed fe_hz [Hz].
 *
 * Inputs per control tick:
 *  - v_alpha, v_beta [V]  : inverter αβ voltage refs actually applied to motor
 *  - i_alpha, i_beta [A]  : measured αβ phase currents (Clarke of i_a, i_b)
 *  - vbus [V]             : DC bus for simple scaling/guarding
 *  - dt_s [s]             : control period
 */
struct ObserverConfig {
  // Motor params (rough values are OK for startup)
  float Rs = 0.100f;     // [ohm] stator phase resistance
  float Ld = 0.00006f;   // [H]   d-axis inductance
  float Lq = 0.00006f;   // [H]   q-axis inductance
  float Ke = 0.020f;     // [V*s/rad] back-EMF constant (electrical)
  float pole_pairs = 1.0f;

  // Filters
  float i_lpf_tau_s = 0.00005f;   // low-pass on current for di/dt estimate
  float emf_lpf_tau_s = 0.00005f; // low-pass on EMF residual

  // PLL gains
  float pll_kp = 200.0f;
  float pll_ki = 2000.0f;

  // Limits
  float fe_min_hz = 0.0f;
  float fe_max_hz = 1500.0f;

  // Numerical guard
  float vbus_min_enable = 3.0f;
};

struct ObserverState {
  float theta_e = 0.0f;   // [rad] 0..2π
  float fe_hz   = 0.0f;   // [Hz] electrical
  float i_alpha_f = 0.0f;
  float i_beta_f  = 0.0f;
  float emf_alpha = 0.0f;
  float emf_beta  = 0.0f;
  float pll_int   = 0.0f;
};

class VoltageModelPLL {
public:
  VoltageModelPLL() = default;
  explicit VoltageModelPLL(const ObserverConfig& cfg) : cfg_(cfg) {}

  void configure(const ObserverConfig& cfg) { cfg_ = cfg; }

  void reset(float theta0 = 0.0f, float fe0_hz = 0.0f) {
    st_ = {};
    st_.theta_e = wrap_(theta0);
    st_.fe_hz = fe0_hz;
  }

  /**
   * Update observer; returns latest electrical angle [rad].
   */
  float update(float v_alpha, float v_beta,
               float i_alpha, float i_beta,
               float vbus, float dt_s)
  {
    using namespace infinity_esc_core::_consts;

    if (dt_s <= 0.0f || vbus < cfg_.vbus_min_enable) {
      // Hold phase; keep θ advancing by current fe
      st_.theta_e = wrap_(st_.theta_e + 2.0f * PI * st_.fe_hz * std::max(0.0f, dt_s));
      return st_.theta_e;
    }

    // Low-pass currents for di/dt approximation
    const float ai = std::clamp(dt_s / std::max(1e-8f, cfg_.i_lpf_tau_s), 0.0f, 1.0f);
    st_.i_alpha_f += ai * (i_alpha - st_.i_alpha_f);
    st_.i_beta_f  += ai * (i_beta  - st_.i_beta_f);

    // Approximate di/dt via first difference on filtered current
    const float didt_alpha = (ai > 0.0f ? (i_alpha - st_.i_alpha_f) / std::max(dt_s, 1e-8f) : 0.0f);
    const float didt_beta  = (ai > 0.0f ? (i_beta  - st_.i_beta_f)  / std::max(dt_s, 1e-8f) : 0.0f);

    // Predict back-EMF from inverter voltage and stator drop: e = v - Rs*i - L*di/dt
    const float e_alpha_raw = v_alpha - cfg_.Rs * i_alpha - cfg_.Lq * didt_alpha;
    const float e_beta_raw  = v_beta  - cfg_.Rs * i_beta  - cfg_.Lq * didt_beta;

    // LPF EMF residuals for robustness
    const float ae = std::clamp(dt_s / std::max(1e-8f, cfg_.emf_lpf_tau_s), 0.0f, 1.0f);
    st_.emf_alpha += ae * (e_alpha_raw - st_.emf_alpha);
    st_.emf_beta  += ae * (e_beta_raw  - st_.emf_beta);

    // Phase detector: reference EMF should align with q-axis
    const float sin_th = std::sin(st_.theta_e);
    const float cos_th = std::cos(st_.theta_e);

    // Project EMF to dq with current theta
    const float e_d =  cos_th * st_.emf_alpha + sin_th * st_.emf_beta;
    const float e_q = -sin_th * st_.emf_alpha + cos_th * st_.emf_beta;
    (void)e_q; // kept for clarity

    // PLL error: drive e_d -> 0
    const float err = e_d;

    // PLL PI -> electrical angular speed
    st_.pll_int += cfg_.pll_ki * err * dt_s;
    const float omega_e = cfg_.pll_kp * err + st_.pll_int; // [rad/s]
    st_.fe_hz = std::clamp(omega_e / (2.0f * PI), cfg_.fe_min_hz, cfg_.fe_max_hz);

    // Integrate theta
    st_.theta_e = wrap_(st_.theta_e + 2.0f * PI * st_.fe_hz * dt_s);
    return st_.theta_e;
  }

  const ObserverState& state() const { return st_; }

private:
  static inline float wrap_(float th) {
    // Fast wrap to [0, 2π)
    if (th >= _consts::TWO_PI || th < 0.0f) {
      th = std::fmod(th, _consts::TWO_PI);
      if (th < 0.0f) th += _consts::TWO_PI;
    }
    return th;
  }

  ObserverConfig cfg_{};
  ObserverState  st_{};
};

} // namespace infinity_esc_core
