/*
 * @file motor_pipeline.cpp
 * @brief Core motor pipeline execution (Orchestrator) using snapshots.
 *
 * Flow:
 * - Acquire shared config view at tick start (RCU/double-buffer pointer).
 * - Populate per-tick state snapshot (Input, Sensors, ADC).
 * - Run control modules writing into state (TorqueShape, BrakeIntent).
 * - Commutation writes PhaseState into ActuationFrame (no duty, no brake).
 * - Modulation writes ActuationMode + duty_q15 based on state.
 * - Apply actuation and commit safety.
 *
 * [placeholder-version: motor_pipeline.cpp v5]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_pipeline_snapshots.hpp>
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

// control (snapshot-based, contract v2+)
void inf_esc_core_motor_torque_shape_eval(
    const motor_api::PipelineConfigSnapshot* cfg,
    motor_api::PipelineStateSnapshot* state) noexcept;

void inf_esc_core_motor_brake_intent_update(
    const motor_api::PipelineConfigSnapshot* cfg,
    motor_api::PipelinePersistentState* rt,
    motor_api::PipelineStateSnapshot* state) noexcept;

// modulation (snapshot-based)
void inf_esc_core_motor_modulation_step(
    const motor_api::PipelineConfigSnapshot* cfg,
    const motor_api::PipelineStateSnapshot* state,
    motor_api::ActuationFrame* frame) noexcept;

} // extern "C"

namespace {

static motor_api::PipelinePersistentState g_motor_rt{};

static inline motor_api::u16 derate_half(motor_api::u16 v) noexcept {
  return static_cast<motor_api::u16>(v >> 1);
}

static inline motor_api::u16 q15_mul(motor_api::u16 a, motor_api::u16 b) noexcept {
  const motor_api::u32 prod = static_cast<motor_api::u32>(a) * static_cast<motor_api::u32>(b);
  return static_cast<motor_api::u16>(prod >> 15);
}

static constexpr motor_api::u16 kMaxQ15 = 32767;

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

  // 2) ACQUIRE CONFIG VIEW (atomic for this tick)
  const motor_api::PipelineConfigSnapshot default_cfg{};
  const motor_api::PipelineConfigSnapshot* cfg = motor_api::pipeline_config_acquire();
  if (!cfg) {
    cfg = &default_cfg;
  }

  // 3) POPULATE PER-TICK STATE SNAPSHOT (stack allocated)
  motor_api::PipelineStateSnapshot st{};
  st.torque_limit_q15 = kMaxQ15;
  st.brake_strength_q15 = 0;

  motor_api::input::make_snapshot(st.input);
  motor_api::sensors::make_snapshot(st.sensors);
  adc_api::make_snapshot(st.adc);

  // 4) CONTROL: TORQUE SHAPING
  inf_esc_core_motor_torque_shape_eval(cfg, &st);

  st.control.drive_q15 = q15_mul(st.input.command_q15, st.torque_limit_q15);
  st.control.flags = st.input.flags;

  if (action == safety_api::SafetyAction::derate) {
    st.control.drive_q15 = derate_half(st.control.drive_q15);
  }

  // 5) CONTROL: BRAKE INTENT (drop-trigger + ramp)
  inf_esc_core_motor_brake_intent_update(cfg, &g_motor_rt, &st);

  // 6) COMMUTATION: PhaseState only
  motor_api::ActuationFrame frame{};
  motor_api::inf_esc_core_motor_scheme_step(&st.input, &st.sensors, &st.control, &frame);

  // 7) MODULATION: mode + duty_q15 (Actuation v5)
  inf_esc_core_motor_modulation_step(cfg, &st, &frame);

  // 8) APPLY ACTUATION
  inner_api::inf_esc_board_apply_actuation(&frame);

  // 9) SAFETY COMMIT
  safety_api::inner_commit(action);
}

} // extern "C"
