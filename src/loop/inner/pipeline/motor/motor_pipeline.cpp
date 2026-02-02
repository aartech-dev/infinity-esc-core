/*
 * @file motor_pipeline.cpp
 * @brief Core motor pipeline execution (Orchestrator).
 *
 * This file ties together Input, Sensors, Safety, Control, and Scheme.
 * It is designed for maximum determinism and minimum latency.
 *
 * [placeholder-version: motor_pipeline.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_input.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_sensors.hpp>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/loop/inner/api/api_apply_actuation.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;
namespace safety_api = inf_esc_core::loop::common::safety::api;
namespace inner_api = inf_esc_core::loop::inner::api;

namespace {

static inline void fill_cutoff_frame(motor_api::ActuationFrame& f) noexcept {
  f = motor_api::ActuationFrame{};

  f.mode = motor_api::ActuationMode::phase_state;

  // Default to float all phases.
  f.phase = motor_api::PhaseState{};
  f.phase.a = motor_api::PhaseDrive::floating;
  f.phase.b = motor_api::PhaseDrive::floating;
  f.phase.c = motor_api::PhaseDrive::floating;
  f.phase._reserved0 = 0;

  // Ensure duties are zero.
  f.duty_a_q15 = 0;
  f.duty_b_q15 = 0;
  f.duty_c_q15 = 0;
  f._reserved2 = 0;

  // Clear flags/reserved fields if present in layout.
  f.flags = 0;
}

static inline motor_api::u16 derate_half(motor_api::u16 v) noexcept {
  return static_cast<motor_api::u16>(v >> 1);
}

} // namespace

extern "C" {

/**
 * @brief Main motor pipeline tick.
 * Called by the inner loop driver (e.g. from a high-priority interrupt).
 */
void inf_esc_core_motor_pipeline_tick() noexcept {

  // 1) SAFETY PRE-CHECK (latched action)
  const safety_api::SafetyAction action = safety_api::inner_action();

  if (action == safety_api::SafetyAction::cutoff) {
    motor_api::ActuationFrame cutoff_frame{};
    fill_cutoff_frame(cutoff_frame);

    inner_api::inf_esc_board_apply_actuation(&cutoff_frame);
    safety_api::inner_commit(safety_api::SafetyAction::cutoff);
    return;
  }

  // 2) SNAPSHOT COLLECTION (stack allocated)
  motor_api::InputSnapshot in_sn{};
  motor_api::SensorsSnapshot s_sn{};
  motor_api::ControlSnapshot c_sn{};

  motor_api::input::make_snapshot(in_sn);
  motor_api::sensors::make_snapshot(s_sn);

  // 3) CONTROL LAW (Core pass-through)
  // Forward-only: drive_q15 is unsigned Q15 [0..32767].
  c_sn.drive_q15 = in_sn.command_q15;
  c_sn.flags = in_sn.flags;

  if (action == safety_api::SafetyAction::derate) {
    c_sn.drive_q15 = derate_half(c_sn.drive_q15);
  }

  // 4) MOTOR SCHEME STEP
  motor_api::ActuationFrame frame{};
  motor_api::inf_esc_core_motor_scheme_step(&in_sn, &s_sn, &c_sn, &frame);

  // 5) APPLY ACTUATION
  inner_api::inf_esc_board_apply_actuation(&frame);

  // 6) SAFETY COMMIT
  safety_api::inner_commit(action);
}

} // extern "C"
