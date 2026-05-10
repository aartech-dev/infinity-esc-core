/**
 * @file control_stub.cpp
 * @brief Core fallback for the external motor control extension ABI.
 *
 * This is a hot-path TU: it is linked when no external control hook is
 * selected and runs once per inner-loop tick. It is also the public
 * baseline that an external control extension may reuse field-by-field
 * via the apply_default_* helpers below.
 *
 * Behaviour (Coren stand-alone path):
 * - drive follows input directly with a defensive Q15 clamp
 * - torque limit stays full scale
 * - brake stays disabled
 * - control flags clear
 * - control extension storage is reset only when transitioning out of an
 *   external schema (avoids redundant per-tick memset on the steady path)
 *
 * The per-field default helpers are extern "C" so an external orchestrator
 * (Engine-side control_orchestrator) can call them as the baseline before
 * overlaying enabled features. The aggregate apply_defaults helper drives
 * the same baseline in a single call.
 *
 * [placeholder-version: control_stub.cpp v3]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_pipeline_snapshots.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;
namespace cfg_api = inf_esc_core::loop::inner::pipeline::api;

#if defined(__GNUC__) || defined(__clang__)
#define INF_ESC_HOT_INLINE inline __attribute__((always_inline))
#else
#define INF_ESC_HOT_INLINE inline
#endif

namespace {

INF_ESC_HOT_INLINE motor_api::u16 clamp_q15(motor_api::u16 v) noexcept {
  return (v > cfg_api::kMaxQ15) ? cfg_api::kMaxQ15 : v;
}

} // namespace

extern "C" {

void inf_esc_core_motor_control_api_rev_1() noexcept {}

// --- Per-field default helpers (extern "C" so external orchestrators may
//     call them as a baseline before overlaying enabled features) ---

void inf_esc_core_motor_control_default_torque_limit_q15(
    motor_api::PipelineStateSnapshot* state) noexcept {
  if (!state) {
    return;
  }
  state->torque_limit_q15 = cfg_api::kMaxQ15;
}

void inf_esc_core_motor_control_default_brake_strength_q15(
    motor_api::PipelineStateSnapshot* state) noexcept {
  if (!state) {
    return;
  }
  state->brake_strength_q15 = 0u;
}

void inf_esc_core_motor_control_default_drive_q15(
    motor_api::PipelineStateSnapshot* state) noexcept {
  if (!state) {
    return;
  }
  // Defensive Q15 clamp: the snapshot producer is supposed to keep input
  // command in [0..32767] but stale rail values or producer regressions
  // must never push the motor pipeline above its documented envelope.
  state->control.drive_q15 = clamp_q15(state->input.command_q15);
}

void inf_esc_core_motor_control_default_flags(
    motor_api::PipelineStateSnapshot* state) noexcept {
  if (!state) {
    return;
  }
  state->control.flags = 0u;
}

void inf_esc_core_motor_control_clear_extension(
    motor_api::PipelinePersistentState* rt) noexcept {
  if (!rt) {
    return;
  }
  // Only clear when we are transitioning from an external schema; once
  // the storage is at schema=0 there is nothing left to wipe per tick.
  if (rt->control_extension_schema == 0u) {
    return;
  }
  rt->control_extension_schema = 0u;
  for (cfg_api::u16 i = 0u; i < cfg_api::kMotorControlStateWordCapacity; ++i) {
    rt->control_extension_words[i] = 0u;
  }
}

// --- Aggregate baseline ---

void inf_esc_core_motor_control_apply_defaults(
    motor_api::PipelineStateSnapshot* state,
    motor_api::PipelinePersistentState* rt) noexcept {
  inf_esc_core_motor_control_default_torque_limit_q15(state);
  inf_esc_core_motor_control_default_brake_strength_q15(state);
  inf_esc_core_motor_control_default_drive_q15(state);
  inf_esc_core_motor_control_default_flags(state);
  inf_esc_core_motor_control_clear_extension(rt);
}

// --- Coren-only entry point ---

void inf_esc_core_motor_control_update(
    const motor_api::PipelineConfigSnapshot* cfg,
    motor_api::PipelinePersistentState* rt,
    motor_api::PipelineStateSnapshot* state) noexcept {
  // cfg is reserved for future per-pipeline tuning; the Coren stub does
  // not read it because its baseline is configuration-free by design.
  (void)cfg;
  inf_esc_core_motor_control_apply_defaults(state, rt);
}

} // extern "C"
