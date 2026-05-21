/**
 * @file test_motor_trace_capture_e2e.cpp
 * @brief End-to-end integration test: inner orchestrator tick -> motor trace +
 *        safety state records flow into the watchdog capture sink with
 *        consistent sequence ordering and decoded trace metadata.
 *
 * Requires INF_ESC_CORE_WATCHDOG_SINK=capture and motor trace pipeline TUs
 * built with INF_ESC_CORE_MOTOR_TRACE_SINK that delivers into unified_state.
 * Registered with the CTest label "integration".
 *
 * [placeholder-version: test_motor_trace_capture_e2e.cpp v2]
 */

#include <cassert>

#include <inf_esc_core/loop/inner/api/api_inner_orchestrator.hpp>
#include <inf_esc_core/loop/outer/watchdog/api_capture.hpp>
#include <inf_esc_core/loop/outer/watchdog/api_unified_state.hpp>
#include <inf_esc_core/loop/outer/watchdog/api_watchdog.hpp>

int main() {
  namespace inner_api = inf_esc_core::loop::inner::api;
  namespace capture_api = inf_esc_core::loop::outer::watchdog::capture::api;
  namespace unified_state_api = inf_esc_core::loop::outer::watchdog::unified_state::api;
  namespace trace_api = inf_esc_core::loop::inner::pipeline::motor::trace::api;

  namespace watchdog_loop_api = inf_esc_core::loop::outer::watchdog::api::loop;

  capture_api::reset();
  inner_api::inf_esc_core_inner_orchestrator_init();
  inner_api::inf_esc_core_inner_orchestrator_tick();

  // The inner tick no longer drives the outer watchdog. Drive it
  // explicitly here to drain the events the inner tick produced.
  watchdog_loop_api::inf_esc_core_watchdog_tick(0u);

  capture_api::CaptureStats stats{};
  capture_api::get_stats(stats);
  assert(stats.count >= 2u);

  bool found_motor_trace = false;
  bool found_safety_state = false;
  trace_api::MotorTraceSample trace_sample{};
  unified_state_api::u32 motor_trace_sequence = 0u;
  unified_state_api::u32 safety_state_sequence = 0u;

  for (capture_api::u32 i = 0u; i < stats.count; ++i) {
    unified_state_api::UnifiedStateRecord record{};
    assert(capture_api::read(i, record) == 1u);

    if (unified_state_api::decode_motor_trace_record(record, trace_sample)) {
      found_motor_trace = true;
      motor_trace_sequence = record.header.sequence;
      assert(record.header.origin == unified_state_api::RecordOrigin::core_motor_trace);
      continue;
    }

    if (record.header.kind == unified_state_api::RecordKind::safety_state) {
      found_safety_state = true;
      safety_state_sequence = record.header.sequence;
    }
  }

  assert(found_motor_trace);
  assert(found_safety_state);
  assert(motor_trace_sequence > 0u);
  assert(safety_state_sequence > motor_trace_sequence);
  // assert(...) compiles out under NDEBUG; mark used so -Werror=unused-but-set-variable stays clean.
  (void)found_motor_trace;
  (void)found_safety_state;
  (void)motor_trace_sequence;
  (void)safety_state_sequence;

  assert(trace_sample.tick_seq == 1u);
  assert(trace_sample.apply_tick == 1u);
  assert(trace_sample.input_latency_ticks == 0u);
  assert(trace_sample.adc_latency_ticks == 0u);
  assert((trace_sample.trace_flags & trace_api::kMotorTraceFlagAdcSnapshotPresent) != 0u);
  assert((trace_sample.trace_flags & trace_api::kMotorTraceFlagActuationApplied) != 0u);

  return 0;
}
