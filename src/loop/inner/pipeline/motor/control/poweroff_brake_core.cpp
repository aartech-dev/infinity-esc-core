/*
 * @file poweroff_brake_core.cpp
 * @brief Power-off brake policy based on vbus threshold (independent of input).
 *
 * Behaviour:
 * - When enabled, if vbus_raw <= enter threshold (and optional itotal gate),
 *   brake is forced to poweroff_brake_strength_q15 and drive is zeroed.
 * - A release threshold provides hysteresis to avoid chatter.
 *
 * [placeholder-version: poweroff_brake_core.cpp v1]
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

void inf_esc_core_motor_poweroff_brake_eval(
    const motor_api::PipelineConfigSnapshot* cfg,
    motor_api::PipelinePersistentState* rt,
    motor_api::PipelineStateSnapshot* state) noexcept {

  if (!state || !rt) {
    return;
  }

  const motor_api::PipelineConfigSnapshot default_cfg{};
  const motor_api::PipelineConfigSnapshot* c = cfg ? cfg : &default_cfg;

  const u32 flags = c->motor.flags;
  const bool enabled = (flags & motor_api::kCfgFlagEnablePoweroffBrake) != 0u;

  if (!enabled) {
    rt->poweroff_brake_active = 0;
    return;
  }

  const u16 vbus = state->adc.vbus_raw;
  const u16 itotal = state->adc.itotal_raw;

  const u16 enter_vbus = c->motor.poweroff_brake_enter_vbus_raw;
  u16 release_vbus = c->motor.poweroff_brake_release_vbus_raw;
  const u16 itotal_min = c->motor.poweroff_brake_itotal_min_raw;

  if (release_vbus < enter_vbus) {
    release_vbus = enter_vbus;
  }

  const bool current_ok = (itotal_min == 0) || (itotal >= itotal_min);

  bool active = (rt->poweroff_brake_active != 0);
  if (!active) {
    if (current_ok && (vbus <= enter_vbus)) {
      active = true;
    }
  } else {
    if (vbus >= release_vbus) {
      active = false;
    }
  }

  rt->poweroff_brake_active = active ? 1 : 0;
  if (!active) {
    return;
  }

  u16 strength = c->motor.poweroff_brake_strength_q15;
  if (strength == 0) {
    strength = kMaxQ15;
  }
  state->brake_strength_q15 = clamp_q15(strength);
  state->control.drive_q15 = 0;
}

} // extern "C"
