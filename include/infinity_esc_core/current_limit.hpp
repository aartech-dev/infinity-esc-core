#pragma once
/**
 * @file current_limit.hpp
 * @brief Current limiting with thermal derating and optional DC-bus foldback.
 */

#include <cstdint>
#include <algorithm>
#include <cmath>

namespace infinity_esc_core {

/**
 * Thermal derating model:
 *  - Below T_nom: scale = 1.0
 *  - Between T_warn_up and T_crit_up: scale linearly down to min_scale_at_crit
 *  - At/above T_crit_up: scale = cutoff? 0.0 : min_scale_at_crit
 * With hysteresis:
 *  - On the way down, use T_warn_dn and T_crit_dn (<= up thresholds)
 */
struct ThermalDerate {
  float T_nom        = 40.0f;  ///< [°C] no derating below this (informative)
  float T_warn_up    = 70.0f;  ///< [°C] start derating rising
  float T_crit_up    = 90.0f;  ///< [°C] critical rising
  float T_warn_dn    = 65.0f;  ///< [°C] end derating falling (hysteresis)
  float T_crit_dn    = 85.0f;  ///< [°C] exit critical falling (hysteresis)
  float min_scale_at_crit = 0.10f; ///< Minimum scale at critical (if not cutoff)
  bool  cutoff_at_crit    = false; ///< If true, scale=0 at/above T_crit_up
};

/**
 * VBUS foldback model (optional):
 *  - At/above V_nom: scale_vbus = 1.0
 *  - Between V_min and V_nom: scale linearly V_min->0, V_nom->1
 *  - Below V_min: scale_vbus = 0
 */
struct VbusFoldback {
  bool  enabled = false;
  float V_nom   = 12.0f; ///< [V] nominal DC bus where no foldback
  float V_min   = 6.0f;  ///< [V] minimum DC bus; below this -> 0
};

/**
 * Config for CurrentLimiter
 */
struct CurrentLimitConfig {
  float Iq_max_base = 25.0f; ///< [A] base max Iq at/under T_nom & V_nom
  float Id_max_base =  5.0f; ///< [A] base max Id (usually small if surface PM)
  ThermalDerate thermal{};
  VbusFoldback  vbus{};
  // Smoothing/hysteresis
  float alpha_smooth = 0.2f; ///< 0..1 exponential smoothing of computed Imax
};

/**
 * CurrentLimiter keeps internal filtered limits and hysteresis state.
 * Usage:
 *   CurrentLimiter lim(cfg);
 *   auto limits = lim.update_limits(temp_C, vbus_V);
 *   lim.apply(iq_ref, id_ref, dt_s); // returns saturated refs
 */
class CurrentLimiter {
public:
  explicit CurrentLimiter(const CurrentLimitConfig& cfg)
  : cfg_(cfg), iq_max_filt_(cfg.Iq_max_base), id_max_filt_(cfg.Id_max_base) {
    normalize_cfg_();
  }

  void configure(const CurrentLimitConfig& cfg) {
    cfg_ = cfg; normalize_cfg_();
  }

  struct Limits {
    float iq_max; ///< filtered Iq max [A]
    float id_max; ///< filtered Id max [A]
    float scale_thermal; ///< 0..1
    float scale_vbus;    ///< 0..1
  };

  /**
   * Recompute filtered limits given temperature/vbus (no time dependence).
   * Call this every control tick before applying to references.
   */
  Limits update_limits(float temperature_C, float vbus_V) {
    const float sT = thermal_scale_(temperature_C);
    const float sV = vbus_scale_(vbus_V);
    const float s  = sT * sV;

    const float iq_max_target = cfg_.Iq_max_base * s;
    const float id_max_target = cfg_.Id_max_base * s;

    // Exponential smoothing (protect against NaN)
    iq_max_filt_ = lerp_safe_(iq_max_filt_, iq_max_target, cfg_.alpha_smooth);
    id_max_filt_ = lerp_safe_(id_max_filt_, id_max_target, cfg_.alpha_smooth);

    Limits out { iq_max_filt_, id_max_filt_, sT, sV };
    return out;
  }

  /**
   * Apply limiting to requested refs (in place) using latest filtered limits.
   * Returns the applied limits for observability.
   */
  Limits apply(float& iq_ref, float& id_ref) const {
    const float iq_abs = std::fabs(iq_ref);
    if (iq_abs > iq_max_filt_) {
      iq_ref = (iq_ref >= 0.0f ? iq_max_filt_ : -iq_max_filt_);
    }
    const float id_abs = std::fabs(id_ref);
    if (id_abs > id_max_filt_) {
      id_ref = (id_ref >= 0.0f ? id_max_filt_ : -id_max_filt_);
    }
    // We also ensure combined magnitude does not exceed vector max (ellipse -> circle)
    const float mag = std::sqrt(iq_ref*iq_ref + id_ref*id_ref);
    const float mag_max = std::max(iq_max_filt_, 1e-6f);
    if (mag > mag_max) {
      const float k = mag_max / mag;
      iq_ref *= k;
      id_ref *= k;
    }
    return { iq_max_filt_, id_max_filt_, last_scale_T_, last_scale_V_ };
  }

  float iq_max() const { return iq_max_filt_; }
  float id_max() const { return id_max_filt_; }

private:
  CurrentLimitConfig cfg_;
  float iq_max_filt_;
  float id_max_filt_;
  // cache last scales for apply()
  float last_scale_T_ = 1.0f;
  float last_scale_V_ = 1.0f;

  void normalize_cfg_() {
    cfg_.Iq_max_base = std::max(0.0f, cfg_.Iq_max_base);
    cfg_.Id_max_base = std::max(0.0f, cfg_.Id_max_base);
    cfg_.alpha_smooth = std::clamp(cfg_.alpha_smooth, 0.0f, 1.0f);
    if (cfg_.thermal.T_warn_dn > cfg_.thermal.T_warn_up)
      cfg_.thermal.T_warn_dn = cfg_.thermal.T_warn_up;
    if (cfg_.thermal.T_crit_dn > cfg_.thermal.T_crit_up)
      cfg_.thermal.T_crit_dn = cfg_.thermal.T_crit_up;
    cfg_.thermal.min_scale_at_crit = std::clamp(cfg_.thermal.min_scale_at_crit, 0.0f, 1.0f);
    if (cfg_.vbus.enabled && cfg_.vbus.V_min > cfg_.vbus.V_nom)
      cfg_.vbus.V_min = cfg_.vbus.V_nom;
  }

  static inline float lerp_safe_(float y, float target, float alpha) {
    if (!std::isfinite(target)) return y;
    if (!std::isfinite(alpha))  return y;
    alpha = std::clamp(alpha, 0.0f, 1.0f);
    return y + alpha * (target - y);
  }

  float thermal_scale_(float T) {
    const auto& th = cfg_.thermal;
    float scale = 1.0f;

    if (T <= th.T_warn_up) {
      // fully available
      scale = 1.0f;
    } else if (T < th.T_crit_up) {
      // linear ramp down
      const float k = (T - th.T_warn_up) / std::max(1e-6f, (th.T_crit_up - th.T_warn_up));
      const float s_min = th.cutoff_at_crit ? 0.0f : th.min_scale_at_crit;
      scale = 1.0f + k * (s_min - 1.0f);
    } else {
      scale = th.cutoff_at_crit ? 0.0f : th.min_scale_at_crit;
    }

    // Downward hysteresis: if we are recovering, use looser thresholds
    // (Approximated here by biasing scale upward between T_crit_dn..T_warn_dn)
    if (T < th.T_crit_up && T > th.T_warn_dn) {
      // Mild "push up" when descending: blend towards 1.0 as T approaches T_warn_dn
      const float krec = (T - th.T_warn_dn) / std::max(1e-6f, (th.T_crit_up - th.T_warn_dn));
      const float bias = (1.0f - scale) * (1.0f - std::clamp(krec, 0.0f, 1.0f));
      scale = std::clamp(scale + bias * 0.2f, 0.0f, 1.0f); // small effect
    }

    last_scale_T_ = std::clamp(scale, 0.0f, 1.0f);
    return last_scale_T_;
  }

  float vbus_scale_(float vbus) {
    if (!cfg_.vbus.enabled) { last_scale_V_ = 1.0f; return 1.0f; }
    const float Vn = std::max(1e-6f, cfg_.vbus.V_nom);
    const float Vm = std::clamp(vbus, 0.0f, Vn);
    float scale = 1.0f;
    if (vbus >= Vn) scale = 1.0f;
    else if (vbus <= cfg_.vbus.V_min) scale = 0.0f;
    else {
      // Linear 0..1 across [V_min, V_nom]
      const float span = std::max(1e-6f, (Vn - cfg_.vbus.V_min));
      scale = (vbus - cfg_.vbus.V_min) / span;
    }
    last_scale_V_ = std::clamp(scale, 0.0f, 1.0f);
    return last_scale_V_;
  }
};

} // namespace infinity_esc_core
