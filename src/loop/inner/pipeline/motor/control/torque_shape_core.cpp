/*
 * @file torque_shape_core.cpp
 * @brief Core torque shaping: forced linear limit from vbus_raw.
 *
 * Produces torque_limit_q15 in range [0..32767] based on vbus_raw.
 * Intended to make startup and low-voltage handling predictable.
 *
 * [placeholder-version: torque_shape_core.cpp v3]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/common/adc/api_adc_input.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_pipeline_snapshots.hpp>

namespace {
  using inf_esc_core::base::u16;
  using inf_esc_core::base::u32;

  static constexpr u16 kMaxQ15 = 32767;

#ifndef INF_ESC_CORE_TORQUE_SHAPE_ENABLED
#define INF_ESC_CORE_TORQUE_SHAPE_ENABLED 1
#endif

  // Raw ADC thresholds (platform-normalized).
  // Set these via build defines per board scaling.
#ifndef INF_ESC_CORE_VBUS_START_RAW
#define INF_ESC_CORE_VBUS_START_RAW 0
#endif

#ifndef INF_ESC_CORE_VBUS_FULL_RAW
#define INF_ESC_CORE_VBUS_FULL_RAW 4095
#endif

  static inline u16 clamp_u16(u16 v, u16 lo, u16 hi) noexcept {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
  }

  static inline u16 lin_map_q15(u16 x, u16 x0, u16 x1) noexcept {
    if (x <= x0) return 0;
    if (x >= x1) return kMaxQ15;

    const u16 dx = static_cast<u16>(x1 - x0);
    const u16 xn = static_cast<u16>(x - x0);

    const u32 num = static_cast<u32>(xn) * static_cast<u32>(kMaxQ15);
    const u16 q15 = static_cast<u16>(num / static_cast<u32>(dx));
    return q15;
  }
}

extern "C" {

// Legacy ABI entrypoint kept intact to avoid breaking existing motor_pipeline.cpp.
void inf_esc_core_motor_torque_shape_eval(
    const inf_esc_core::loop::common::adc::input::api::AdcInputSnapshot* adc_sn,
    u16* torque_limit_q15_out) noexcept {

  if (!torque_limit_q15_out) {
    return;
  }

#if (INF_ESC_CORE_TORQUE_SHAPE_ENABLED == 0)
  (void)adc_sn;
  *torque_limit_q15_out = kMaxQ15;
  return;
#else
  if (!adc_sn) {
    *torque_limit_q15_out = kMaxQ15;
    return;
  }

  const u16 vbus = adc_sn->vbus_raw;
  const u16 v0 = static_cast<u16>(INF_ESC_CORE_VBUS_START_RAW);
  const u16 v1 = static_cast<u16>(INF_ESC_CORE_VBUS_FULL_RAW);

  if (v1 <= v0) {
    *torque_limit_q15_out = kMaxQ15;
    return;
  }

  const u16 lim = lin_map_q15(vbus, v0, v1);
  *torque_limit_q15_out = clamp_u16(lim, 0, kMaxQ15);
#endif
}

// Snapshot ABI entrypoint (new): reads cfg, writes state.
// This is NOT used unless motor_pipeline.cpp is updated to call it.
void inf_esc_core_motor_torque_shape_eval_snap(
    const inf_esc_core::loop::inner::pipeline::motor::api::PipelineConfigSnapshot* cfg,
    inf_esc_core::loop::inner::pipeline::motor::api::PipelineStateSnapshot* state) noexcept {

  using motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

  if (!state) {
    return;
  }

#if (INF_ESC_CORE_TORQUE_SHAPE_ENABLED == 0)
  (void)cfg;
  state->torque_limit_q15 = kMaxQ15;
  return;
#else
  const motor_api::PipelineConfigSnapshot default_cfg{};
  const motor_api::PipelineConfigSnapshot* c = cfg ? cfg : &default_cfg;

  const bool enabled = (c->flags & motor_api::kCfgFlagEnableTorqueShape) != 0u;
  if (!enabled) {
    state->torque_limit_q15 = kMaxQ15;
    return;
  }

  const u16 vbus = state->adc.vbus_raw;
  const u16 v0 = c->vbus_start_raw;
  const u16 v1 = c->vbus_full_raw;

  if (v1 <= v0) {
    state->torque_limit_q15 = kMaxQ15;
    return;
  }

  const u16 lim = lin_map_q15(vbus, v0, v1);
  state->torque_limit_q15 = clamp_u16(lim, 0, kMaxQ15);
#endif
}

} // extern "C"
