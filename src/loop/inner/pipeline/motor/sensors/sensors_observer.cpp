/**
 * @file sensors_observer.cpp
 * @brief Sensorless observer backend TU (Core) using a voltage-model PLL.
 *
 * The platform layer provides the observer sample inputs (v_alpha, v_beta,
 * i_alpha, i_beta, vbus, dt_s). This TU estimates electrical angle and maps
 * it into a 6-step sector in range [0..5].
 *
 * Concurrency: single producer (inner loop). All TU-local static state is
 * mutated only by inf_esc_core_motor_sensors_sector_0_5 and read by the
 * paired flags / angle accessors from the same caller.
 *
 * Trigonometry: this TU intentionally does NOT pull in `<cmath>` / libm.
 * sin/cos use a Bhaskara I polynomial approximation valid on [0, π] with a
 * mirrored second-half [π, 2π], giving roughly 0.1° accuracy at the cost of
 * a few multiplications. That is well within the resolution required by a
 * 6-step sector decision (60°) and by the 16-bit angle output. A higher-
 * order commutation provider may override this TU through the CMake hook
 * inf_esc_extend_motor_sensors_selection if it needs different precision.
 *
 * Wrap to [0, 2π) is iterative (subtract / add). PLL deltas are small so the
 * loop typically runs zero or one iterations per tick.
 *
 * [placeholder-version: sensors_observer.cpp v5]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/init_registry/api_init_registry.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_sensors.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/sensors/detail/api_platform_observer.hpp>

namespace obs_detail = inf_esc_core::loop::inner::pipeline::motor::sensors::detail;
namespace cfg_api = inf_esc_core::loop::inner::pipeline::api;

#if defined(__GNUC__) || defined(__clang__)
#define INF_ESC_HOT_INLINE inline __attribute__((always_inline))
#else
#define INF_ESC_HOT_INLINE inline
#endif

namespace {

using inf_esc_core::base::u8;
using inf_esc_core::base::u16;

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;
constexpr float kHalfPi = kPi * 0.5f;
constexpr float kInvTwoPi = 1.0f / kTwoPi;
constexpr float kEps = 1.0e-8f;
constexpr float kQ16TurnScale = 65536.0f * kInvTwoPi;
constexpr float kFivePiSq = 5.0f * kPi * kPi;

struct ObserverState {
  float theta_e = 0.0f;
  float fe_hz = 0.0f;
  float i_alpha_f = 0.0f;
  float i_beta_f = 0.0f;
  float emf_alpha = 0.0f;
  float emf_beta = 0.0f;
  float pll_int = 0.0f;
};

obs_detail::ObserverConfig g_cfg{};
obs_detail::ObserverConfig g_cfg_hal{};
bool g_cfg_override_enabled = false;
ObserverState g_st{};
u8 g_last_sector = 0;
u16 g_last_flags = 0;
u16 g_last_angle_q16 = 0;
u8 g_last_angle_valid = 0;

INF_ESC_HOT_INLINE float clampf(float v, float lo, float hi) noexcept {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return v;
}

INF_ESC_HOT_INLINE float maxf(float a, float b) noexcept {
  return (a > b) ? a : b;
}

INF_ESC_HOT_INLINE float absf(float v) noexcept {
  return (v < 0.0f) ? -v : v;
}

// Iterative wrap to [0, 2π). PLL deltas stay small so this typically runs
// 0–1 iterations per tick. No std::fmod -> no libm dependency.
INF_ESC_HOT_INLINE float wrap_0_2pi(float th) noexcept {
  while (th >= kTwoPi) th -= kTwoPi;
  while (th < 0.0f)    th += kTwoPi;
  return th;
}

// Bhaskara I sin approximation, valid on [0, π].
//   sin(x) ≈ 16 x (π − x) / (5 π² − 4 x (π − x))
// Max error ≈ 0.0016 (~0.1°) across [0, π].
INF_ESC_HOT_INLINE float bhaskara_sin_pi_range(float x) noexcept {
  const float xpix = x * (kPi - x);
  return (16.0f * xpix) / (kFivePiSq - 4.0f * xpix);
}

// Sin over the full circle by reflecting [π, 2π] onto [0, π] with a sign flip.
INF_ESC_HOT_INLINE float fast_sin(float x) noexcept {
  x = wrap_0_2pi(x);
  if (x <= kPi) {
    return bhaskara_sin_pi_range(x);
  }
  return -bhaskara_sin_pi_range(x - kPi);
}

INF_ESC_HOT_INLINE float fast_cos(float x) noexcept {
  // cos(x) = sin(x + π/2). The wrap inside fast_sin handles the new range.
  return fast_sin(x + kHalfPi);
}

INF_ESC_HOT_INLINE u8 sector_from_theta(float th) noexcept {
  const float sector_f = th * (6.0f * kInvTwoPi);
  int s = static_cast<int>(sector_f);
  if (s < 0) s = 0;
  if (s > 5) s = 5;
  return static_cast<u8>(s);
}

INF_ESC_HOT_INLINE u16 angle_q16_from_theta(float th) noexcept {
  const float wrapped = wrap_0_2pi(th);
  const float qf = wrapped * kQ16TurnScale;
  int q = static_cast<int>(qf);
  if (q < 0) q = 0;
  if (q > 65535) q = 65535;
  return static_cast<u16>(q);
}

INF_ESC_HOT_INLINE void sanitize_config(obs_detail::ObserverConfig& cfg) noexcept {
  if (cfg.i_lpf_tau_s < kEps) cfg.i_lpf_tau_s = kEps;
  if (cfg.emf_lpf_tau_s < kEps) cfg.emf_lpf_tau_s = kEps;
  if (cfg.fe_max_hz < cfg.fe_min_hz) cfg.fe_max_hz = cfg.fe_min_hz;
  if (cfg.vbus_min_enable < 0.0f) cfg.vbus_min_enable = 0.0f;
}

INF_ESC_HOT_INLINE void reset_state(float theta0 = 0.0f, float fe0_hz = 0.0f) noexcept {
  g_st = {};
  g_st.theta_e = wrap_0_2pi(theta0);
  g_st.fe_hz = fe0_hz;
}

INF_ESC_HOT_INLINE void apply_config_from_snapshot(const cfg_api::MotorObserverConfig& src) noexcept {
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
}

INF_ESC_HOT_INLINE float update_observer(const obs_detail::ObserverSample& in) noexcept {
  const float dt = in.dt_s;
  if (dt <= 0.0f) {
    return g_st.theta_e;
  }

  if (in.vbus < g_cfg.vbus_min_enable) {
    g_st.theta_e = wrap_0_2pi(g_st.theta_e + kTwoPi * g_st.fe_hz * dt);
    return g_st.theta_e;
  }

  const float ai = clampf(dt / maxf(kEps, g_cfg.i_lpf_tau_s), 0.0f, 1.0f);
  g_st.i_alpha_f += ai * (in.i_alpha - g_st.i_alpha_f);
  g_st.i_beta_f += ai * (in.i_beta - g_st.i_beta_f);

  const float inv_dt = 1.0f / maxf(dt, kEps);
  const float didt_alpha = (ai > 0.0f) ? (in.i_alpha - g_st.i_alpha_f) * inv_dt : 0.0f;
  const float didt_beta = (ai > 0.0f) ? (in.i_beta - g_st.i_beta_f) * inv_dt : 0.0f;

  const float e_alpha_raw = in.v_alpha - g_cfg.Rs * in.i_alpha - g_cfg.Lq * didt_alpha;
  const float e_beta_raw = in.v_beta - g_cfg.Rs * in.i_beta - g_cfg.Lq * didt_beta;

  const float ae = clampf(dt / maxf(kEps, g_cfg.emf_lpf_tau_s), 0.0f, 1.0f);
  g_st.emf_alpha += ae * (e_alpha_raw - g_st.emf_alpha);
  g_st.emf_beta += ae * (e_beta_raw - g_st.emf_beta);

  const float sin_th = fast_sin(g_st.theta_e);
  const float cos_th = fast_cos(g_st.theta_e);

  const float e_d = cos_th * g_st.emf_alpha + sin_th * g_st.emf_beta;
  const float err = e_d;

  g_st.pll_int += g_cfg.pll_ki * err * dt;
  const float omega_e = g_cfg.pll_kp * err + g_st.pll_int;
  g_st.fe_hz = clampf(omega_e * kInvTwoPi, g_cfg.fe_min_hz, g_cfg.fe_max_hz);

  g_st.theta_e = wrap_0_2pi(g_st.theta_e + kTwoPi * g_st.fe_hz * dt);
  return g_st.theta_e;
}

::inf_esc_core::init_registry::InitStatus
sensors_observer_backend_init() noexcept {
  // Linker-pinned revision gate for the platform observer ABI. Direct call
  // (rather than a volatile pointer) so LTO/DCE cannot drop the dependency.
  obs_detail::inf_esc_core_hal_observer_api_rev_1();

  obs_detail::inf_esc_core_hal_observer_init();

  obs_detail::ObserverConfig cfg{};
  obs_detail::inf_esc_core_hal_observer_get_config(&cfg);
  g_cfg = cfg;
  g_cfg_hal = cfg;
  g_cfg_override_enabled = false;
  sanitize_config(g_cfg);
  reset_state();
  return ::inf_esc_core::init_registry::InitStatus::kOk;
}

} // namespace

// v2.1.0 Phase 2 migration.
INF_ESC_REGISTER_INIT_V2(
    motor_sensors_observer,
    &sensors_observer_backend_init,
    nullptr,
    ::inf_esc_core::init_registry::EntryKind::kCoreInit,
    0u);

extern "C" {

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
