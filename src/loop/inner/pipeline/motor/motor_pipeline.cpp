/*
 * @file motor_pipeline.cpp
 * @brief Core motor pipeline execution (Orchestrator).
 *
 * This file ties together Input, Sensors, Safety, Control, Commutation, and Modulation.
 * It is designed for maximum determinism and minimum latency.
 *
 * [placeholder-version: motor_pipeline.cpp v3]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_input.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_sensors.hpp>
#include <inf_esc_core/loop/common/adc/api_adc_input.hpp>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/loop/inner/api/api_apply_actuation.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;
namespace adc_api = inf_esc_core::loop::common::adc::input::api;
namespace safety_api = inf_esc_core::loop::common::safety::api;
namespace inner_api = inf_esc_core::loop::inner::api;

extern "C" {

// control
void inf_esc_core_motor_brake_intent_update(motor_api::u16 current_q15, motor_api::u16* strength_out) noexcept;

void inf_esc_core_motor_torque_shape_eval(
    const adc_api::AdcInputSnapshot* adc_sn,
    motor_api::u16* torque_limit_q15_out) noexcept;

// modulation
void inf_esc_core_motor_modulation_step(
    const motor_api::ControlSnapshot* c_sn,
    motor_api::u16 brake_strength_q15,
    motor_api::ActuationFrame* frame) noexcept;

} // extern "C"

namespace {

static inline void fill_cutoff_frame(motor_api::ActuationFrame& f) noexcept {
  f = motor_api::ActuationFrame{};

  f.mode = motor_api::ActuationMode::floating;

  f.phase = motor_api::PhaseState{};
  f.phase.a = motor_api::PhaseDrive::floating;
  f.phase.b = motor_api::PhaseDrive::floating;
  f.phase.c = motor_api::PhaseDrive::floating;
  f.phase._reserved0 = 0;

  f.duty_q15 = 0;
  f._reserved = 0;
  f.flags = 0;
}

static inline motor_api::u16 derate_half(motor_api::u16 v) noexcept {
  return static_cast<motor_api::u16>(v >> 1);
}

static inline motor_api::u16 q15_mul(motor_api::u16 a, motor_api::u16 b) noexcept {
  const motor_api::u32 prod = static_cast<motor_api::u32>(a) * static_cast<motor_api::u32>(b);
  return static_cast<motor_api::u16>(prod >> 15);
}

static constexpr motor_api::u16 kMaxQ15 = 32767;

} // namespace

extern "C" {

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
  adc_api::AdcInputSnapshot adc_sn{};

  motor_api::input::make_snapshot(in_sn);
  motor_api::sensors::make_snapshot(s_sn);
  adc_api::make_snapshot(adc_sn);

  // 3) CONTROL: TORQUE SHAPING (forced linear limit from vbus_raw)
  motor_api::u16 torque_limit_q15 = kMaxQ15;
  inf_esc_core_motor_torque_shape_eval(&adc_sn, &torque_limit_q15);

  c_sn.drive_q15 = q15_mul(in_sn.command_q15, torque_limit_q15);
  c_sn.flags = in_sn.flags;

  if (action == safety_api::SafetyAction::derate) {
    c_sn.drive_q15 = derate_half(c_sn.drive_q15);
  }

  // 4) CONTROL: BRAKE INTENT (drop-trigger + ramp)
  motor_api::u16 brake_strength_q15 = 0;
  inf_esc_core_motor_brake_intent_update(in_sn.command_q15, &brake_strength_q15);

  // 5) COMMUTATION: PhaseState only (no duties, no braking)
  motor_api::ActuationFrame frame{};
  motor_api::inf_esc_core_motor_scheme_step(&in_sn, &s_sn, &c_sn, &frame);

  // 6) MODULATION: set mode and duty based on drive and brake intent
  inf_esc_core_motor_modulation_step(&c_sn, brake_strength_q15, &frame);

  // 7) APPLY ACTUATION
  inner_api::inf_esc_board_apply_actuation(&frame);

  // 8) SAFETY COMMIT
  safety_api::inner_commit(action);
}

} // extern "C"
