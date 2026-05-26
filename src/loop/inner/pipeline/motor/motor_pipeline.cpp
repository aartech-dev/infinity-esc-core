/**
 * @file motor_pipeline.cpp
 * @brief Core motor pipeline orchestrator (snapshot-driven inner loop).
 *
 * Flow per tick:
 *   1. Decode safety action; cutoff hard-overrides everything else.
 *   2. Require an ADC snapshot when the orchestrator demands one;
 *      otherwise fall through to a fail-safe cutoff frame.
 *   3. Acquire a config-snapshot view (RCU / double-buffer pointer).
 *   4. Build the per-tick PipelineStateSnapshot (input, sensors, ADC).
 *   5. Hand off to the external control extension via
 *      inf_esc_core_motor_control_update; this is the single hook the
 *      external provider uses to install its full control orchestration.
 *   6. If a sensorless startup is active, ship its frame; otherwise run
 *      commutation + modulation.
 *   7. Apply derate when safety requested it.
 *   8. Emit motor trace (compile-time gated) and apply actuation.
 *
 * Concurrency: single producer (inner loop). Module-local statics are
 * mutated only from the orchestrator's own tick path. Explicit re-init
 * is provided through inf_esc_core_motor_pipeline_init for fault-recovery
 * and test reset; the lazy startup gate is reset from there.
 *
 * Performance posture: this TU is the channel coordinator, not a cycle
 * packer. The fastest paths (control orchestration, commutation
 * variants, observer flavours) live behind the external override hooks
 * and are owned by the selected provider TUs.
 *
 * [placeholder-version: motor_pipeline.cpp v20]
 */

#include <inf_esc_core/init_registry/api_init_registry.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_pipeline_snapshots.hpp>
#include "snapshot_fallback.hpp"
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_input.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_sensors.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/startup/sensorless/api/api_startup_sensorless.hpp>
#include <inf_esc_core/loop/common/adc/input/api_adc_input.hpp>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_apply_actuation.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_modulation.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_trace.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;
namespace startup_api = inf_esc_core::loop::inner::pipeline::motor::startup::sensorless::api;
namespace adc_api = inf_esc_core::loop::common::adc::input::api;
namespace safety_api = inf_esc_core::loop::common::safety::api;
namespace trace_api = inf_esc_core::loop::inner::pipeline::motor::trace::api;
namespace inner_api = inf_esc_core::loop::inner::api;
namespace mod_api = inf_esc_core::loop::inner::pipeline::motor::api::modulation;

#ifndef INF_ESC_CORE_REQUIRE_ORCHESTRATOR_ADC_SNAPSHOT
#define INF_ESC_CORE_REQUIRE_ORCHESTRATOR_ADC_SNAPSHOT 1
#endif

#ifndef INF_ESC_CORE_ENABLE_MOTOR_TRACE
#define INF_ESC_CORE_ENABLE_MOTOR_TRACE 0
#endif

// Last-good-snapshot fallback budget (Task #34 — drone safety).
// When make_snapshot() returns a snapshot flagged as broken/unknown,
// the inner loop reuses the previous good snapshot for up to this many
// consecutive ticks. After the budget, safety trips to cutoff and the
// motor receives a floating ActuationFrame. Default 960 ticks =
// ~10 ms @ 96 kHz inner loop. Override at board level via
// target_compile_definitions().
#ifndef REMORA_LAST_GOOD_SNAPSHOT_MAX_STALE_TICKS
#define REMORA_LAST_GOOD_SNAPSHOT_MAX_STALE_TICKS 960u
#endif

extern "C" {

// External control extension (resolved via Core control selection hook).
void inf_esc_core_motor_control_update(
    const motor_api::PipelineConfigSnapshot* cfg,
    motor_api::PipelinePersistentState* rt,
    motor_api::PipelineStateSnapshot* state) noexcept;

} // extern "C"

namespace {

const motor_api::PipelineConfigSnapshot g_default_cfg{};
const motor_api::PipelineConfigSnapshot* g_last_cfg = nullptr;
motor_api::PipelinePersistentState g_motor_rt{};
bool g_startup_init = false;
#if INF_ESC_CORE_ENABLE_MOTOR_TRACE
trace_api::u32 g_trace_tick_seq = 0;
#endif

// Task #34 fallback state. Single-producer (inner loop tick); no
// synchronisation needed. Resettable via motor_pipeline_init for
// fault recovery / host-test reuse. Policy logic lives in
// snapshot_fallback.hpp so unit tests can exercise it without
// pulling the rest of the pipeline.
namespace pipeline_detail = inf_esc_core::loop::inner::pipeline::motor::detail;
pipeline_detail::SnapshotFallbackState g_snapshot_fallback{};

// Task #18 — bootstrap phase 7 (first_motor_command) latches on the
// first apply_actuation call whose ActuationFrame is non-floating.
// Weak default in inner_orchestrator.cpp; strong override comes from
// Engine bootstrap on boards that link it.
bool g_first_motor_command_captured = false;

constexpr motor_api::u16 derate_half(motor_api::u16 v) noexcept {
  return static_cast<motor_api::u16>(v >> 1);
}

constexpr motor_api::u8 action_to_raw(safety_api::SafetyAction action) noexcept {
  return static_cast<motor_api::u8>(action);
}

inline void fill_cutoff_frame(motor_api::ActuationFrame& f) noexcept {
  // Default-constructed ActuationFrame already maps to the documented
  // cutoff baseline (mode = floating, all phases floating, duty = 0,
  // flags = 0, extension cleared). One assignment, no per-field redundancy.
  f = motor_api::ActuationFrame{};
}

inline void apply_derate_to_frame(motor_api::ActuationFrame& frame) noexcept {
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
inline void emit_motor_trace(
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

void inf_esc_core_motor_pipeline_init() noexcept {
  // Reset the orchestrator's lazy state so a fresh startup-init runs on
  // the next tick and any cached config-snapshot pointer is re-resolved.
  // The control-extension persistent state (g_motor_rt) is left untouched
  // on purpose: that buffer is owned by whichever external control
  // provider claims the extension slot, not by the orchestrator.
  g_startup_init = false;
  g_last_cfg = nullptr;
  g_first_motor_command_captured = false;

  // Task #34: reset last-good-snapshot fallback state. Production boot
  // arrives here with everything already zero (file-scope statics);
  // host tests and fault recovery may call init() again, so clear
  // explicitly.
  g_snapshot_fallback = pipeline_detail::SnapshotFallbackState{};
}

motor_api::u8 inf_esc_core_motor_pipeline_tick(
    const adc_api::AdcInputSnapshot* adc_sn,
    inf_esc_core::base::u8 safety_action_raw) noexcept {

#if INF_ESC_CORE_ENABLE_MOTOR_TRACE
  const trace_api::u32 trace_tick_seq = ++g_trace_tick_seq;
#endif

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

    inner_api::apply_actuation(&cutoff_frame);
    return action_to_raw(safety_api::SafetyAction::cutoff);
  }

#if INF_ESC_CORE_REQUIRE_ORCHESTRATOR_ADC_SNAPSHOT
  if (!adc_sn) {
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
    inner_api::apply_actuation(&cutoff_frame);
    return action_to_raw(safety_api::SafetyAction::cutoff);
  }
#endif

  const motor_api::PipelineConfigSnapshot* cfg = motor_api::pipeline_config_acquire();
  if (!cfg) {
    cfg = &g_default_cfg;
  }

  if (cfg != g_last_cfg) {
    motor_api::sensors::configure(cfg);
    g_last_cfg = cfg;
  }

  if (!g_startup_init) {
    // Use the inline startup wrapper that pins the rev_1 and scheme-init
    // symbols at link time through direct calls (no volatile-pointer
    // trickery that LTO/DCE could optimise away).
    startup_api::init();
    g_startup_init = true;
  }

  motor_api::PipelineStateSnapshot st{};
  st.torque_limit_q15 = motor_api::PipelineStateSnapshot{}.torque_limit_q15;
  st.brake_strength_q15 = 0u;

  motor_api::input::make_snapshot(st.input);
  motor_api::sensors::make_snapshot(st.sensors);
  if (adc_sn) {
    st.adc = *adc_sn;
  }

  // Task #34: last-good-snapshot fallback. Policy in snapshot_fallback.hpp.
  // Bad-quality snapshot within budget: st is overwritten with last-good
  // and returns true. Outside budget: returns false -> fail-safe cutoff
  // frame. Happy path: st saved as new last-good.
  if (!pipeline_detail::snapshot_fallback_apply(
          g_snapshot_fallback,
          st,
          REMORA_LAST_GOOD_SNAPSHOT_MAX_STALE_TICKS)) {
    motor_api::ActuationFrame cutoff_frame{};
    fill_cutoff_frame(cutoff_frame);
#if INF_ESC_CORE_ENABLE_MOTOR_TRACE
    emit_motor_trace(
        trace_tick_seq,
        &st.input,
        adc_sn,
        &cutoff_frame,
        action,
        safety_api::SafetyAction::cutoff,
        0u,
        0u);
#endif
    inner_api::apply_actuation(&cutoff_frame);
    return action_to_raw(safety_api::SafetyAction::cutoff);
  }

  inf_esc_core_motor_control_update(cfg, &g_motor_rt, &st);

  const bool poweroff_active =
      (st.control.flags & motor_api::kControlFlagPoweroffActive) != 0u;
  const bool motor_run_blocked =
      (st.control.flags & motor_api::kControlFlagMotorRunBlocked) != 0u;

  if (poweroff_active || motor_run_blocked) {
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
      inner_api::apply_actuation(&startup_frame);
      return action_to_raw(action);
    }
  }

  motor_api::ActuationFrame frame{};
  motor_api::inf_esc_core_motor_scheme_step(&st.input, &st.sensors, &st.control, &frame);
  mod_api::inf_esc_core_motor_modulation_step(cfg, &st, &frame);

  if (action == safety_api::SafetyAction::derate) {
    apply_derate_to_frame(frame);
  }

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

  // Task #18: first_motor_command boundary. The very first non-floating
  // ActuationFrame emitted by the pipeline marks "motor actually got a
  // command". Weak extern is the same one inner_orchestrator declares;
  // strong override from Engine bootstrap when linked.
  if (!g_first_motor_command_captured &&
      frame.mode != motor_api::ActuationMode::floating) {
    extern void inf_esc_engine_bootstrap_phase_snapshot(
        motor_api::u8 phase_id) noexcept;
    inf_esc_engine_bootstrap_phase_snapshot(7u);  // first_motor_command
    g_first_motor_command_captured = true;
  }

  inner_api::apply_actuation(&frame);

  return action_to_raw(action);
}

} // extern "C"

namespace {
// v2.1.0 Phase 3.B registry wrapper. Replaces the explicit
// `inf_esc_core_motor_pipeline_init()` call previously made by
// `inner_orchestrator_init`. The pipeline init re-arms the lazy
// startup gate (g_startup_init = false) so the next tick rebuilds
// from a clean state.
//
// Link order: this registration sits in motor_pipeline.cpp, which
// is typically linked after backend TUs. The registry iterator
// walks in link order, so the pipeline re-arm runs AFTER backends
// have published their latches — the correct ordering for a fresh
// startup window.
::inf_esc_core::init_registry::InitStatus
motor_pipeline_init_v2() noexcept {
    inf_esc_core_motor_pipeline_init();
    return ::inf_esc_core::init_registry::InitStatus::kOk;
}
}  // namespace

INF_ESC_REGISTER_INIT_V2(
    motor_pipeline_core,
    &motor_pipeline_init_v2,
    nullptr,
    ::inf_esc_core::init_registry::EntryKind::kCoreInit,
    0u);
