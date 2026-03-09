/*
* @file modulation_pwm.cpp
 * @brief Core PWM modulation mapping for Actuation v6.
 *
 * Contract:
 * - Commutation sets PhaseState only.
 * - Modulation sets ActuationMode + duty_q15 based on drive and brake intent.
 *
 * [placeholder-version: modulation_pwm.cpp v4]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_pipeline_snapshots.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

namespace {

static inline void clear_blend_extension(motor_api::ActuationFrame* frame) noexcept {
  frame->flags &= ~(motor_api::kActuationFlagBlendQ15Valid | motor_api::kActuationFlagDutyAbcValid);
  frame->blend_q15 = 0;
  frame->_reserved1 = 0;
  frame->duty_abc = motor_api::DutyAbcQ15{};
}

} // namespace

extern "C" {

void inf_esc_core_motor_modulation_step(
    const motor_api::PipelineConfigSnapshot* cfg,
    const motor_api::PipelineStateSnapshot* state,
    motor_api::ActuationFrame* frame) noexcept {

  if (!state || !frame) {
    return;
  }
  (void)cfg;

  const motor_api::u16 brake_strength = state->brake_strength_q15;
  const motor_api::u16 drive = state->control.drive_q15;

  if (brake_strength > 0) {
    clear_blend_extension(frame);
    frame->mode = motor_api::ActuationMode::brake;
    frame->duty_q15 = brake_strength;
    return;
  }

  if (drive > 0) {
    frame->mode = motor_api::ActuationMode::drive;
    frame->duty_q15 = drive;
    return;
  }

  clear_blend_extension(frame);
  frame->mode = motor_api::ActuationMode::floating;
  frame->duty_q15 = 0;
}

} // extern "C"
