/*
* @file modulation_pwm.cpp
 * @brief Core PWM modulation mapping for Actuation v5.
 *
 * Contract:
 * - Commutation sets PhaseState only.
 * - Modulation sets ActuationMode + duty_q15 based on drive and brake intent.
 *
 * [placeholder-version: modulation_pwm.cpp v3]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_pipeline_snapshots.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

extern "C" {

void inf_esc_core_motor_modulation_step(
    const motor_api::PipelineConfigSnapshot* cfg,
    const motor_api::PipelineStateSnapshot* state,
    motor_api::ActuationFrame* frame) noexcept {

  if (!state || !frame) {
    return;
  }

  const motor_api::PipelineConfigSnapshot default_cfg{};
  const motor_api::PipelineConfigSnapshot* c = cfg ? cfg : &default_cfg;

  const motor_api::u32 brake_mask =
      (motor_api::kCfgFlagEnableBrakeIntent | motor_api::kCfgFlagEnablePoweroffBrake);
  const bool brake_enabled = (c->motor.flags & brake_mask) != 0u;

  const motor_api::u16 brake_strength = brake_enabled ? state->brake_strength_q15 : 0;
  const motor_api::u16 drive = state->control.drive_q15;

  if (brake_strength > 0) {
    frame->mode = motor_api::ActuationMode::brake;
    frame->duty_q15 = brake_strength;
    return;
  }

  if (drive > 0) {
    frame->mode = motor_api::ActuationMode::drive;
    frame->duty_q15 = drive;
    return;
  }

  frame->mode = motor_api::ActuationMode::floating;
  frame->duty_q15 = 0;
}

} // extern "C"
