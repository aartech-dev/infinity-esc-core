/**
 * @file test_watchdog_capture_integration.cpp
 * @brief Subsystem integration test: safety publish -> watchdog tick -> capture sink.
 *
 * Requires INF_ESC_CORE_WATCHDOG_SINK=capture; otherwise the capture ring
 * stays empty and the sequence/kind assertions below cannot be satisfied.
 * Registered with CTest label "integration".
 *
 * [placeholder-version: test_watchdog_capture_integration.cpp v2]
 */

#include <cassert>

#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/loop/outer/watchdog/api_capture.hpp>
#include <inf_esc_core/loop/outer/watchdog/api_watchdog.hpp>

int main() {
    namespace safety_api = inf_esc_core::loop::common::safety::api;
    namespace capture_api = inf_esc_core::loop::outer::watchdog::capture::api;
    namespace unified_state_api = inf_esc_core::loop::outer::watchdog::unified_state::api;

    safety_api::init();
    capture_api::reset();
    inf_esc_core::loop::outer::watchdog::api::loop::inf_esc_core_watchdog_init();

    safety_api::SafetyEvent first{};
    first.code = 10;
    first.severity = safety_api::Severity::warning;
    first.source = safety_api::EventSource::system;
    first.timestamp = 100;
    first.context = 1;
    safety_api::publish(first);

    safety_api::SafetyEvent second{};
    second.code = 11;
    second.severity = safety_api::Severity::critical;
    second.source = safety_api::EventSource::motor;
    second.timestamp = 200;
    second.context = 2;
    safety_api::publish(second);

    inf_esc_core::loop::outer::watchdog::api::loop::inf_esc_core_watchdog_tick(0u);

    capture_api::CaptureStats stats{};
    capture_api::get_stats(stats);
    assert(stats.capacity >= 4u);
    assert(stats.count == 3u);
    assert(stats.drop_count == 0u);
    assert(stats.total_written == 3u);
    assert(stats.latest_sequence == 3u);

    unified_state_api::UnifiedStateRecord record0{};
    unified_state_api::UnifiedStateRecord record1{};
    unified_state_api::UnifiedStateRecord record2{};
    assert(capture_api::read(0u, record0) == 1u);
    assert(capture_api::read(1u, record1) == 1u);
    assert(capture_api::read(2u, record2) == 1u);
    assert(capture_api::read(3u, record2) == 0u);
    // assert(...) compiles out under NDEBUG; mark used so -Werror=unused-variable stays clean.
    (void)record0;
    (void)record1;
    (void)record2;

    assert(record0.header.kind == unified_state_api::RecordKind::safety_event);
    assert(record0.payload.safety_event.code == 10u);
    assert(record0.header.sequence == 1u);

    assert(record1.header.kind == unified_state_api::RecordKind::safety_event);
    assert(record1.payload.safety_event.code == 11u);
    assert(record1.header.sequence == 2u);

    assert(record2.header.kind == unified_state_api::RecordKind::safety_state);
    assert(record2.header.sequence == 3u);
    assert((record2.header.flags & unified_state_api::kUnifiedStateFlagLatchedSnapshot) != 0u);

    return 0;
}
