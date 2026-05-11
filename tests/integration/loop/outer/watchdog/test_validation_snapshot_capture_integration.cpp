/**
 * @file test_validation_snapshot_capture_integration.cpp
 * @brief Integration test: inner orchestrator tick -> validation snapshot
 *        flowed via the capture sink (assertion-based ring inspection).
 *
 * Requires INF_ESC_CORE_WATCHDOG_SINK=capture.
 * Registered with CTest label "integration".
 *
 * [placeholder-version: test_validation_snapshot_capture_integration.cpp v2]
 */

#include <cassert>

#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/loop/inner/api/api_inner_orchestrator.hpp>
#include <inf_esc_core/loop/outer/watchdog/api_capture.hpp>
#include <inf_esc_core/loop/outer/watchdog/api_validation.hpp>
#include <inf_esc_core/loop/outer/watchdog/api_watchdog.hpp>

int main() {
    namespace safety_api = inf_esc_core::loop::common::safety::api;
    namespace inner_api = inf_esc_core::loop::inner::api;
    namespace capture_api = inf_esc_core::loop::outer::watchdog::capture::api;
    namespace validation_api = inf_esc_core::loop::outer::watchdog::validation::api;

    capture_api::reset();

    validation_api::ValidationSnapshot snapshot{};
    validation_api::collect_snapshot(snapshot);
    assert(snapshot.boot_stage == validation_api::BootStage::unknown);
    assert(snapshot.reset_cause == validation_api::ResetCause::unknown);

    inner_api::inf_esc_core_inner_orchestrator_init();

    validation_api::collect_snapshot(snapshot);
    assert(snapshot.boot_stage == validation_api::BootStage::runtime_ready);
    assert(snapshot.identity.build_profile != nullptr);
    assert(snapshot.identity.board_name != nullptr);
    assert(snapshot.identity.mcu_family != nullptr);

    safety_api::publish_event(
        0x2201u,
        safety_api::Severity::warning,
        safety_api::EventSource::system,
        77u,
        99u);

    inner_api::inf_esc_core_inner_orchestrator_tick();

    // Inner tick no longer drives the outer watchdog; pump it manually
    // so the published event reaches the capture sink.
    inf_esc_core::loop::outer::watchdog::api::loop::inf_esc_core_watchdog_tick(0u);

    validation_api::collect_snapshot(snapshot);
    assert(snapshot.boot_stage == validation_api::BootStage::runtime_active);
    assert((snapshot.snapshot_flags & validation_api::kValidationSnapshotFlagCaptureActive) != 0u);
    assert((snapshot.snapshot_flags & validation_api::kValidationSnapshotFlagLatestEventValid) != 0u);
    assert((snapshot.snapshot_flags & validation_api::kValidationSnapshotFlagLatestStateValid) != 0u);
    assert((snapshot.snapshot_flags & validation_api::kValidationSnapshotFlagLatestMotorTraceValid) != 0u);
    assert((snapshot.snapshot_flags & validation_api::kValidationSnapshotFlagSafeStateActive) == 0u);

    assert(snapshot.capture_count >= 3u);
    assert(snapshot.capture_total_written >= snapshot.capture_count);
    assert(snapshot.capture_latest_sequence >= snapshot.latest_state_sequence);
    assert(snapshot.latest_event_sequence > 0u);
    assert(snapshot.latest_state_sequence > snapshot.latest_event_sequence);
    assert(snapshot.latest_motor_trace_sequence > 0u);

    assert(snapshot.latest_watchdog_event.code == 0x2201u);
    assert(snapshot.latest_watchdog_event.timestamp == 77u);
    assert(snapshot.latest_watchdog_event.context == 99u);

    assert(snapshot.latest_watchdog_state.active_faults == 0u);
    assert(snapshot.latest_watchdog_state.mode == safety_api::SafetyMode::ok);

    assert(snapshot.latest_motor_trace.tick_seq == 1u);
    assert(snapshot.latest_motor_trace.apply_tick == 1u);

    assert(snapshot.hardware_fault_flags == 0u);
    assert(snapshot.reset_cause == validation_api::ResetCause::unknown);

    return 0;
}
