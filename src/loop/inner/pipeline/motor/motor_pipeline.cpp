/*
 * @file motor_pipeline.cpp
 * @brief Core motor pipeline execution (Orchestrator) using snapshots.
 *
 * Flow:
 * - Acquire a shared config view at tick start (RCU/double-buffer pointer).
 * - Populate per-tick state snapshot (Input, Sensors, ADC).
 * - Run control extension ABI (torque shape, brake intent, poweroff brake).
 * - Compute base drive from input and torque limit.
 * - Commutation writes PhaseState into ActuationFrame (no duty, no brake).
 * - Modulation writes ActuationMode + duty_q15 based on state.
 * - Apply actuation (safety commit is handled by orchestrator).
 *
 * [placeholder-version: motor_pipeline.cpp v18]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_pipeline_snapshots.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_input.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_sensors.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/startup/sensorless/api/api_startup_sensorless.hpp>
#include <inf_esc_core/loop/common/adc/input/api_adc_input.hpp>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_apply_actuation.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_trace.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;
namespace startup_api = inf_esc_core::loop::inner::pipeline::motor::startup::sensorless::api;
namespace adc_api = inf_esc_core::loop::common::adc::input::api;
namespace safety_api = inf_esc_core::loop::common::safety::api;
namespace trace_api = inf_esc_core::loop::inner::pipeline::motor::trace::api;
namespace inner_api = inf_esc_core::loop::inner::api;

#ifndef INF_ESC_CORE_REQUIRE_ORCHESTRATOR_ADC_SNAPSHOT
#define INF_ESC_CORE_REQUIRE_ORCHESTRATOR_ADC_SNAPSHOT 1
#endif

#ifndef INF_ESC_CORE_ENABLE_MOTOR_TRACE
#define INF_ESC_CORE_ENABLE_MOTOR_TRACE 0
#endif

extern "C" {

// Engine-owned control extensions (resolved via Core control selection hook).
void inf_esc_core_motor_torque_shape_eval(
    const motor_api::PipelineConfigSnapshot* cfg,
    motor_api::PipelinePersistentState* rt,
    motor_api::PipelineStateSnapshot* state) noexcept;

void inf_esc_core_motor_brake_intent_update(
    const motor_api::PipelineConfigSnapshot* cfg,
    motor_api::PipelinePersistentState* rt,
    motor_api::PipelineStateSnapshot* state) noexcept;

void inf_esc_core_motor_poweroff_brake_eval(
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

static const motor_api::PipelineConfigSnapshot g_default_cfg{};
static const motor_api::PipelineConfigSnapshot* g_last_cfg = nullptr;
static motor_api::PipelinePersistentState g_motor_rt{};
static bool g_startup_init = false;
#if INF_ESC_CORE_ENABLE_MOTOR_TRACE
static trace_api::u32 g_trace_tick_seq = 0;
#endif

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

static inline motor_api::u8 action_to_raw(safety_api::SafetyAction action) noexcept {
  return static_cast<motor_api::u8>(action);
}

static inline void apply_derate_to_frame(motor_api::ActuationFrame& frame) noexcept {
  if (frame.mode != motor_api::ActuationMode::drive
      && frame.mode != motor_api::ActuationMode::brake) {
    return;
  }

  frame.duty_q15 = derate_half(frame.duty_q15);

  if ((frame.flags & motor_api::kActuationFlagBlendQ15Valid) != 0u) {
    frame.blend_q15 = derate_half(frame.blend_q15);
  }
  if ((frame.flags & motor_api::kActuationFlagDutyAbcValid) != 0u) {
    frame.duty_abc.a_q15 = derate_half(frame.duty_abc.a_q15);
    frame.duty_abc.b_q15 = derate_half(frame.duty_abc.b_q15);
    frame.duty_abc.c_q15 = derate_half(frame.duty_abc.c_q15);
  }
}

#if INF_ESC_CORE_ENABLE_MOTOR_TRACE
static inline void emit_motor_trace(
    trace_api::u32 tick_seq,
    const motor_api::InputSnapshot* input,
    const adc_api::AdcInputSnapshot* adc,
    const motor_api::ActuationFrame* frame,
    safety_api::SafetyAction requested_action,
    safety_api::SafetyAction applied_action,
    trace_api::u8 startup_active,
    trace_api::u8 extra_flags) noexcept {
  trace_api::MotorTraceSample sample{};
  sample.tick_seq = tick_seq;
  sample.input_sample_tick = tick_seq;
  sample.adc_sample_tick = tick_seq;
  sample.apply_tick = tick_seq;
  sample.input_latency_ticks = 0;
  sample.adc_latency_ticks = 0;

  if (input) {
    sample.input_command_q15 = input->command_q15;
    sample.input_flags = input->flags;
  }
  if (adc) {
    sample.adc_vbus_raw = adc->vbus_raw;
    sample.adc_itotal_raw = adc->itotal_raw;
    sample.trace_flags = static_cast<trace_api::u8>(
        sample.trace_flags | trace_api::kMotorTraceFlagAdcSnapshotPresent);
  }
  if (frame) {
    sample.duty_q15 = frame->duty_q15;
    sample.trace_flags = static_cast<trace_api::u8>(
        sample.trace_flags | trace_api::kMotorTraceFlagActuationApplied);
  }

  sample.requested_action = action_to_raw(requested_action);
  sample.applied_action = action_to_raw(applied_action);
  sample.startup_active = startup_active;
  sample.trace_flags = static_cast<trace_api::u8>(sample.trace_flags | extra_flags);

  trace_api::loop::inf_esc_core_motor_trace_on_sample(&sample);
}
#endif

} // namespace

extern "C" {

motor_api::u8 inf_esc_core_motor_pipeline_tick(
    const adc_api::AdcInputSnapshot* adc_sn,
    inf_esc_core::base::u8 safety_action_raw) noexcept {

#if INF_ESC_CORE_ENABLE_MOTOR_TRACE
  const trace_api::u32 trace_tick_seq = ++g_trace_tick_seq;
#endif

  // 1) SAFETY PRE-CHECK (latched action provided by orchestrator)
  safety_api::SafetyAction action = safety_api::SafetyAction::allow;
  if (safety_action_raw <= static_cast<inf_esc_core::base::u8>(safety_api::SafetyAction::cutoff)) {
    action = static_cast<safety_api::SafetyAction>(safety_action_raw);
  }

  if (action == safety_api::SafetyAction::cutoff) {
    motor_api::ActuationFrame cutoff_frame{};
    fill_cutoff_frame(cutoff_frame);
#if INF_ESC_CORE_ENABLE_MOTOR_TRACE
    emit_motor_trace(
        trace_tick_seq,
        nullptr,
        adc_sn,
        &cutoff_frame,
        action,
        safety_api::SafetyAction::cutoff,
        0u,
        0u);
#endif

    inner_api::inf_esc_core_hal_apply_actuation(&cutoff_frame);
    return action_to_raw(safety_api::SafetyAction::cutoff);
  }

#if INF_ESC_CORE_REQUIRE_ORCHESTRATOR_ADC_SNAPSHOT
  if (!adc_sn) {
    // Fail-safe: do not take a late ADC sample inside motor pipeline.
    motor_api::ActuationFrame cutoff_frame{};
    fill_cutoff_frame(cutoff_frame);
#if INF_ESC_CORE_ENABLE_MOTOR_TRACE
    emit_motor_trace(
        trace_tick_seq,
        nullptr,
        nullptr,
        &cutoff_frame,
        action,
        safety_api::SafetyAction::cutoff,
        0u,
        trace_api::kMotorTraceFlagFailSafeCutoff);
#endif
    inner_api::inf_esc_core_hal_apply_actuation(&cutoff_frame);
    return action_to_raw(safety_api::SafetyAction::cutoff);
  }
#endif

  // 2) ACQUIRE CONFIG VIEW (atomic for this tick)
  const motor_api::PipelineConfigSnapshot* cfg = motor_api::pipeline_config_acquire();
  if (!cfg) {
    cfg = &g_default_cfg;
  }

  if (cfg != g_last_cfg) {
    motor_api::sensors::configure(cfg);
    g_last_cfg = cfg;
  }

  if (!g_startup_init) {
    void (*volatile rev)() noexcept = &startup_api::inf_esc_core_motor_startup_sensorless_api_rev_1;
    (void)rev;
    startup_api::inf_esc_core_motor_startup_sensorless_init();
    g_startup_init = true;
  }

  // 3) POPULATE PER-TICK STATE SNAPSHOT (stack allocated)
  motor_api::PipelineStateSnapshot st{};
  st.torque_limit_q15 = kMaxQ15;
  st.brake_strength_q15 = 0;

  motor_api::input::make_snapshot(st.input);
  motor_api::sensors::make_snapshot(st.sensors);
  if (adc_sn) {
    st.adc = *adc_sn;
  }

  // 4) CONTROL: extension ABI (Engine hook may provide implementation)
  inf_esc_core_motor_torque_shape_eval(cfg, &g_motor_rt, &st);

  st.control.drive_q15 = q15_mul(st.input.command_q15, st.torque_limit_q15);
  st.control.flags = st.input.flags;

  inf_esc_core_motor_brake_intent_update(cfg, &g_motor_rt, &st);
  inf_esc_core_motor_poweroff_brake_eval(cfg, &g_motor_rt, &st);
  const bool poweroff_active = (g_motor_rt.poweroff_brake_active != 0u);
  const motor_api::u16 motor_start_vbus = cfg->motor.motor_start_vbus_raw;
  const bool motor_vbus_ready = (motor_start_vbus == 0u) || (st.adc.vbus_raw >= motor_start_vbus);
  if (!motor_vbus_ready) {
    st.control.drive_q15 = 0;
  }

  // 5) STARTUP: sensorless startup module (compile-time selected TU)
  if (poweroff_active || !motor_vbus_ready) {
    // Keep startup runtime reset while power-off brake is active or vbus gate blocks motor run.
    startup_api::inf_esc_core_motor_startup_sensorless_init();
    st.startup_sensorless_state = 0;
    st.startup_sensorless_active = 0;
    st.startup_sensorless_handoff_ready = 0;
    st.startup_sensorless_flags = 0;
  } else {
    startup_api::StartupSensorlessStatus startup_status{};
    motor_api::ActuationFrame startup_frame{};

    const startup_api::MotorStartupSensorlessConfig* startup_cfg = &cfg->motor.startup_sensorless;
    startup_api::inf_esc_core_motor_startup_sensorless_tick(
        startup_cfg,
        &st.input,
        &st.sensors,
        &st.control,
        &st.adc,
        &startup_frame,
        &startup_status);

    st.startup_sensorless_state = static_cast<motor_api::u8>(startup_status.state);
    st.startup_sensorless_active = startup_status.startup_sensorless_active;
    st.startup_sensorless_handoff_ready = startup_status.startup_sensorless_handoff_ready;
    st.startup_sensorless_flags = startup_status.startup_sensorless_flags;

    if (startup_status.startup_sensorless_active != 0u) {
      if (action == safety_api::SafetyAction::derate) {
        apply_derate_to_frame(startup_frame);
      }
#if INF_ESC_CORE_ENABLE_MOTOR_TRACE
      emit_motor_trace(
          trace_tick_seq,
          &st.input,
          &st.adc,
          &startup_frame,
          action,
          action,
          1u,
          trace_api::kMotorTraceFlagStartupActuation);
#endif
      inner_api::inf_esc_core_hal_apply_actuation(&startup_frame);
      return action_to_raw(action);
    }
  }

  // 6) COMMUTATION: PhaseState only
  motor_api::ActuationFrame frame{};
  motor_api::inf_esc_core_motor_scheme_step(&st.input, &st.sensors, &st.control, &frame);

  // 7) MODULATION: mode + duty_q15 (+ optional blend extension, Actuation v6)
  inf_esc_core_motor_modulation_step(cfg, &st, &frame);

  if (action == safety_api::SafetyAction::derate) {
    apply_derate_to_frame(frame);
  }

  // 8) APPLY ACTUATION
#if INF_ESC_CORE_ENABLE_MOTOR_TRACE
  emit_motor_trace(
      trace_tick_seq,
      &st.input,
      &st.adc,
      &frame,
      action,
      action,
      0u,
      0u);
#endif
  inner_api::inf_esc_core_hal_apply_actuation(&frame);

  return action_to_raw(action);
}

} // extern "C"
