/*
* @file torque_shape_core.cpp
 * @brief Core torque shaping based on vbus_raw using precomputed slope (no division in inner loop).
 *
 * Behaviour:
 * - If disabled: torque_limit_q15 = 32767
 * - Else: torque_limit_q15 = clamp((vbus_raw - vbus_start_raw) * vbus_slope_q15, 0..32767)
 *
 * Notes:
 * - vbus_slope_q15 is expected to be precomputed by the publisher side (Outer) or by the publication wrapper.
 *
 * [placeholder-version: torque_shape_core.cpp v5]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_pipeline_snapshots.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

namespace {
  using inf_esc_core::base::u16;
  using inf_esc_core::base::u32;

  static constexpr u16 kMaxQ15 = 32767;

  static inline u16 clamp_q15(u32 v) noexcept {
    return (v > static_cast<u32>(kMaxQ15)) ? kMaxQ15 : static_cast<u16>(v);
  }
} // namespace

extern "C" {

void inf_esc_core_motor_torque_shape_eval(
    const inf_esc_core::loop::inner::pipeline::motor::api::PipelineConfigSnapshot* cfg,
    inf_esc_core::loop::inner::pipeline::motor::api::PipelineStateSnapshot* state) noexcept {

  if (!state) {
    return;
  }

  const motor_api::PipelineConfigSnapshot default_cfg{};
  const motor_api::PipelineConfigSnapshot* c = cfg ? cfg : &default_cfg;

  const u32 flags = c->motor.flags;
  const bool enabled = (flags & motor_api::kCfgFlagEnableTorqueShape) != 0u;

  if (!enabled) {
    state->torque_limit_q15 = kMaxQ15;
    return;
  }

  const u16 vbus = state->adc.vbus_raw;
  const u16 v0 = c->motor.vbus_start_raw;

  if (vbus <= v0) {
    state->torque_limit_q15 = 0;
    return;
  }

  const u16 slope_q15 = c->motor.vbus_slope_q15;

  const u32 diff = static_cast<u32>(vbus - v0);
  const u32 calculated = diff * static_cast<u32>(slope_q15);

  state->torque_limit_q15 = clamp_q15(calculated);
}

} // extern "C"
