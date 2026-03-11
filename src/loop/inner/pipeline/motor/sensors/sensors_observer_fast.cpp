/*
 * @file sensors_observer_fast.cpp
 * @brief Sensorless observer backend TU (Core) without libm dependencies.
 *
 * This backend avoids <cmath> and uses incremental sin/cos integration with
 * periodic normalization. It is intended for MCUs without FPU.
 *
 * [placeholder-version: sensors_observer_fast.cpp v3]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_sensors.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/sensors/detail/api_platform_observer.hpp>

namespace obs_detail = inf_esc_core::loop::inner::pipeline::motor::sensors::detail;
namespace cfg_api = inf_esc_core::loop::inner::pipeline::api;

namespace {

using inf_esc_core::base::u8;
using inf_esc_core::base::u16;

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr float kInvTwoPi = 0.15915494309189533577f;
constexpr float kEps = 1.0e-8f;
constexpr float kQ16TurnScale = 65536.0f * kInvTwoPi;
constexpr u16 kNormInterval = 128;

struct ObserverState {
  float theta_e = 0.0f;
  float fe_hz = 0.0f;
  float i_alpha_f = 0.0f;
  float i_beta_f = 0.0f;
  float emf_alpha = 0.0f;
  float emf_beta = 0.0f;
  float pll_int = 0.0f;
  float sin_th = 0.0f;
  float cos_th = 1.0f;
  u16 norm_counter = 0;
};

static obs_detail::ObserverConfig g_cfg{};
static obs_detail::ObserverConfig g_cfg_hal{};
static bool g_cfg_override_enabled = false;
static float g_i_lpf_tau_inv = 1.0f / kEps;
static float g_emf_lpf_tau_inv = 1.0f / kEps;
static ObserverState g_st{};
static u8 g_last_sector = 0;
static u16 g_last_flags = 0;
static u16 g_last_angle_q16 = 0;
static u8 g_last_angle_valid = 0;

static inline float clampf(float v, float lo, float hi) noexcept {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return v;
}

static inline float maxf(float a, float b) noexcept {
  return (a > b) ? a : b;
}

static inline float wrap_0_2pi(float th) noexcept {
  if (th >= kTwoPi) {
    const int cycles = static_cast<int>(th * kInvTwoPi);
    th -= static_cast<float>(cycles) * kTwoPi;
    if (th >= kTwoPi) {
      th -= kTwoPi;
    }
  } else if (th < 0.0f) {
    const int cycles = static_cast<int>((-th) * kInvTwoPi) + 1;
    th += static_cast<float>(cycles) * kTwoPi;
  }
  return th;
}

static inline u8 sector_from_theta(float th) noexcept {
  const float sector_f = th * (6.0f * kInvTwoPi);
  int s = static_cast<int>(sector_f);
  if (s < 0) s = 0;
  if (s > 5) s = 5;
  return static_cast<u8>(s);
}

static inline u16 angle_q16_from_theta(float th) noexcept {
  const float wrapped = wrap_0_2pi(th);
  const float qf = wrapped * kQ16TurnScale;
  int q = static_cast<int>(qf);
  if (q < 0) q = 0;
  if (q > 65535) q = 65535;
  return static_cast<u16>(q);
}

static inline void sanitize_config(obs_detail::ObserverConfig& cfg) noexcept {
  if (cfg.i_lpf_tau_s < kEps) cfg.i_lpf_tau_s = kEps;
  if (cfg.emf_lpf_tau_s < kEps) cfg.emf_lpf_tau_s = kEps;
  if (cfg.fe_max_hz < cfg.fe_min_hz) cfg.fe_max_hz = cfg.fe_min_hz;
  if (cfg.vbus_min_enable < 0.0f) cfg.vbus_min_enable = 0.0f;
}

static inline void refresh_config_cache() noexcept {
  g_i_lpf_tau_inv = 1.0f / g_cfg.i_lpf_tau_s;
  g_emf_lpf_tau_inv = 1.0f / g_cfg.emf_lpf_tau_s;
}

static inline void reset_state(float theta0 = 0.0f, float fe0_hz = 0.0f) noexcept {
  g_st = {};
  g_st.theta_e = wrap_0_2pi(theta0);
  g_st.fe_hz = fe0_hz;
  g_st.sin_th = 0.0f;
  g_st.cos_th = 1.0f;
  g_st.norm_counter = 0;
}

static inline void apply_config_from_snapshot(const cfg_api::MotorObserverConfig& src) noexcept {
  g_cfg.Rs = src.Rs;
  g_cfg.Ld = src.Ld;
  g_cfg.Lq = src.Lq;
  g_cfg.Ke = src.Ke;
  g_cfg.pole_pairs = src.pole_pairs;

  g_cfg.i_lpf_tau_s = src.i_lpf_tau_s;
  g_cfg.emf_lpf_tau_s = src.emf_lpf_tau_s;

  g_cfg.pll_kp = src.pll_kp;
  g_cfg.pll_ki = src.pll_ki;

  g_cfg.fe_min_hz = src.fe_min_hz;
  g_cfg.fe_max_hz = src.fe_max_hz;

  g_cfg.vbus_min_enable = src.vbus_min_enable;
  sanitize_config(g_cfg);
  refresh_config_cache();
}

static inline void update_trig(float dtheta) noexcept {
  const float sin_old = g_st.sin_th;
  const float cos_old = g_st.cos_th;

  g_st.sin_th = sin_old + dtheta * cos_old;
  g_st.cos_th = cos_old - dtheta * sin_old;

  g_st.norm_counter = static_cast<u16>(g_st.norm_counter + 1);
  if (g_st.norm_counter >= kNormInterval) {
    g_st.norm_counter = 0;
    const float mag2 = g_st.sin_th * g_st.sin_th + g_st.cos_th * g_st.cos_th;
    const float k = 1.5f - 0.5f * mag2;
    g_st.sin_th *= k;
    g_st.cos_th *= k;
  }
}

static inline float update_observer(const obs_detail::ObserverSample& in) noexcept {
  const float dt = in.dt_s;
  if (dt <= 0.0f) {
    return g_st.theta_e;
  }

  const bool pll_enabled = (in.vbus >= g_cfg.vbus_min_enable);

  if (pll_enabled) {
    const float ai = clampf(dt * g_i_lpf_tau_inv, 0.0f, 1.0f);
    g_st.i_alpha_f += ai * (in.i_alpha - g_st.i_alpha_f);
    g_st.i_beta_f += ai * (in.i_beta - g_st.i_beta_f);

    const float inv_dt = 1.0f / maxf(dt, kEps);
    const float didt_alpha = (ai > 0.0f) ? (in.i_alpha - g_st.i_alpha_f) * inv_dt : 0.0f;
    const float didt_beta = (ai > 0.0f) ? (in.i_beta - g_st.i_beta_f) * inv_dt : 0.0f;

    const float e_alpha_raw = in.v_alpha - g_cfg.Rs * in.i_alpha - g_cfg.Lq * didt_alpha;
    const float e_beta_raw = in.v_beta - g_cfg.Rs * in.i_beta - g_cfg.Lq * didt_beta;

    const float ae = clampf(dt * g_emf_lpf_tau_inv, 0.0f, 1.0f);
    g_st.emf_alpha += ae * (e_alpha_raw - g_st.emf_alpha);
    g_st.emf_beta += ae * (e_beta_raw - g_st.emf_beta);

    const float e_d = g_st.cos_th * g_st.emf_alpha + g_st.sin_th * g_st.emf_beta;
    const float err = e_d;

    g_st.pll_int += g_cfg.pll_ki * err * dt;
    const float omega_e = g_cfg.pll_kp * err + g_st.pll_int;
    g_st.fe_hz = clampf(omega_e * kInvTwoPi, g_cfg.fe_min_hz, g_cfg.fe_max_hz);
  }

  const float dtheta = kTwoPi * g_st.fe_hz * dt;
  g_st.theta_e = wrap_0_2pi(g_st.theta_e + dtheta);
  update_trig(dtheta);

  return g_st.theta_e;
}

} // namespace

extern "C" {

void inf_esc_core_motor_sensors_api_rev_1() noexcept {}

void inf_esc_core_motor_sensors_api_rev_2() noexcept {}

void inf_esc_core_motor_sensors_init() noexcept {
  void (*volatile rev)() noexcept = &obs_detail::inf_esc_core_hal_observer_api_rev_1;
  (void)rev;

  obs_detail::inf_esc_core_hal_observer_init();

  obs_detail::ObserverConfig cfg{};
  obs_detail::inf_esc_core_hal_observer_get_config(&cfg);
  g_cfg = cfg;
  g_cfg_hal = cfg;
  g_cfg_override_enabled = false;
  sanitize_config(g_cfg);
  refresh_config_cache();
  reset_state();
}

void inf_esc_core_motor_sensors_configure(
    const cfg_api::PipelineConfigSnapshot* cfg) noexcept {
  if (!cfg) {
    return;
  }

  const bool enable_override =
      (cfg->motor.flags & cfg_api::kMotorCfgFlagEnableObserverConfig) != 0u;

  if (!enable_override) {
    if (g_cfg_override_enabled) {
      g_cfg = g_cfg_hal;
      g_cfg_override_enabled = false;
      sanitize_config(g_cfg);
      refresh_config_cache();
    }
    return;
  }

  g_cfg_override_enabled = true;
  apply_config_from_snapshot(cfg->motor.observer);
}

inf_esc_core::base::u8 inf_esc_core_motor_sensors_sector_0_5() noexcept {
  obs_detail::ObserverSample sample{};
  obs_detail::inf_esc_core_hal_observer_sample(&sample);

  g_last_flags = sample.flags;

  const float theta = update_observer(sample);
  g_last_sector = sector_from_theta(theta);
  g_last_angle_q16 = angle_q16_from_theta(theta);
  g_last_angle_valid = (sample.dt_s > 0.0f && sample.vbus >= g_cfg.vbus_min_enable) ? 1u : 0u;
  return g_last_sector;
}

inf_esc_core::base::u16 inf_esc_core_motor_sensors_flags() noexcept {
  return g_last_flags;
}

inf_esc_core::base::u16 inf_esc_core_motor_sensors_angle_q16() noexcept {
  return g_last_angle_q16;
}

inf_esc_core::base::u8 inf_esc_core_motor_sensors_angle_valid() noexcept {
  return g_last_angle_valid;
}

} // extern "C"
