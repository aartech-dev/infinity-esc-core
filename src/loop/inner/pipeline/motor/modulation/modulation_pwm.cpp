/**
 * @file modulation_pwm.cpp
 * @brief Core PWM modulation mapping for Actuation v6.
 *
 * Contract:
 * - Commutation sets PhaseState only.
 * - Modulation sets ActuationMode + duty_q15 based on drive and brake intent.
 * - Mode priority: brake (when brake_strength_q15 > 0) > drive > floating.
 *
 * Frame extension policy (blend_q15 + duty_abc + their flag bits):
 * - Brake and floating modes ALWAYS clear the extension fields and flags;
 *   per-phase duty has no meaning when the output is short-braked or floating.
 * - Drive mode behaviour is selected at compile time:
 *     INF_ESC_CORE_MODULATION_EXTERNAL_EXTENSION undefined (default, Core-only):
 *         drive mode also clears the extension fields, guaranteeing that
 *         apply_actuation never consumes stale per-phase data.
 *     INF_ESC_CORE_MODULATION_EXTERNAL_EXTENSION defined:
 *         drive mode preserves whatever the upstream commutation TU placed
 *         in the frame extension during the same tick. This opens a channel
 *         for an external commutation provider to deliver per-phase duty.
 *
 * [placeholder-version: modulation_pwm.cpp v5]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_modulation.hpp>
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

void inf_esc_core_motor_modulation_api_rev_1() noexcept {}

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
#if !defined(INF_ESC_CORE_MODULATION_EXTERNAL_EXTENSION)
    // Pure Core: drop any extension flags / payload that may have been left
    // in the frame by an upstream contributor. With no external commutation
    // provider in this build, those values are stale or uninitialised and
    // must not propagate to apply_actuation.
    clear_blend_extension(frame);
#endif
    frame->mode = motor_api::ActuationMode::drive;
    frame->duty_q15 = drive;
    return;
  }

  clear_blend_extension(frame);
  frame->mode = motor_api::ActuationMode::floating;
  frame->duty_q15 = 0;
}

} // extern "C"
