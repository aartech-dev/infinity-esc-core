/**
 * @file test_unified_state_unit.cpp
 * @brief Unit tests for the watchdog UnifiedState record contract (Core).
 *
 * Self-contained: exercises only inline helpers and static asserts in
 * api_unified_state.hpp + api_capture.hpp + api_validation.hpp. No
 * linkage against the watchdog implementation is required, so this test
 * runs regardless of which sink the build selects.
 *
 * Coverage:
 *  - ABI sizes / alignments are runtime-asserted alongside the
 *    compile-time static_asserts (so a layout drift surfaces both at
 *    build and at test time).
 *  - RecordKind / RecordOrigin enum values are pinned, including
 *    external_extension = 128 (the extension surface for downstream
 *    providers — Core never emits these but consumers may see them).
 *  - make_*_record helpers stamp header fields correctly and copy the
 *    payload byte-for-byte.
 *  - decode_motor_trace_record returns false for kind / size mismatches
 *    and true for a valid record.
 *  - ValidationSnapshot value-init produces a clean baseline.
 *
 * [placeholder-version: test_unified_state_unit.cpp v1]
 */

#include <inf_esc_core/loop/outer/watchdog/api_capture.hpp>
#include <inf_esc_core/loop/outer/watchdog/api_unified_state.hpp>
#include <inf_esc_core/loop/outer/watchdog/api_validation.hpp>
#include <support/inf_test_runner.hpp>

namespace unified_state_api = inf_esc_core::loop::outer::watchdog::unified_state::api;
namespace capture_api = inf_esc_core::loop::outer::watchdog::capture::api;
namespace validation_api = inf_esc_core::loop::outer::watchdog::validation::api;
namespace safety_api = inf_esc_core::loop::common::safety::api;
namespace trace_api = inf_esc_core::loop::inner::pipeline::motor::trace::api;

namespace {

void abi_layout_is_locked() {
    INF_TEST_CASE("abi_layout_is_locked");
    // Match the static_asserts in api_unified_state.hpp / api_capture.hpp
    // so a layout drift fails both at compile time and at test runtime.
    INF_TEST_REQUIRE_EQ(sizeof(unified_state_api::UnifiedStateHeader), 20u);
    INF_TEST_REQUIRE_EQ(alignof(unified_state_api::UnifiedStateHeader), 4u);

    INF_TEST_REQUIRE_EQ(sizeof(unified_state_api::UnifiedStatePayload),
                        static_cast<unsigned>(unified_state_api::kUnifiedStatePayloadBytes));
    INF_TEST_REQUIRE_EQ(alignof(unified_state_api::UnifiedStatePayload), 4u);

    INF_TEST_REQUIRE_EQ(sizeof(unified_state_api::UnifiedStateRecord), 84u);
    INF_TEST_REQUIRE_EQ(alignof(unified_state_api::UnifiedStateRecord), 4u);

    INF_TEST_REQUIRE_EQ(sizeof(capture_api::CaptureStats), 20u);
    INF_TEST_REQUIRE_EQ(alignof(capture_api::CaptureStats), 4u);
}

void enum_values_are_pinned() {
    INF_TEST_CASE("enum_values_are_pinned");
    // Wire numbers — never reuse, never reorder.
    INF_TEST_REQUIRE_EQ(static_cast<unsigned>(unified_state_api::RecordKind::safety_event), 1u);
    INF_TEST_REQUIRE_EQ(static_cast<unsigned>(unified_state_api::RecordKind::safety_state), 2u);
    INF_TEST_REQUIRE_EQ(static_cast<unsigned>(unified_state_api::RecordKind::motor_trace), 3u);
    INF_TEST_REQUIRE_EQ(static_cast<unsigned>(unified_state_api::RecordKind::external_extension), 128u);

    INF_TEST_REQUIRE_EQ(static_cast<unsigned>(unified_state_api::RecordOrigin::core_watchdog), 1u);
    INF_TEST_REQUIRE_EQ(static_cast<unsigned>(unified_state_api::RecordOrigin::core_motor_trace), 2u);
    INF_TEST_REQUIRE_EQ(static_cast<unsigned>(unified_state_api::RecordOrigin::external_extension), 128u);

    INF_TEST_REQUIRE_EQ(unified_state_api::kUnifiedStateAbiRev, 1u);
    INF_TEST_REQUIRE_EQ(unified_state_api::kUnifiedStateFlagNone, 0u);
    INF_TEST_REQUIRE_EQ(unified_state_api::kUnifiedStateFlagLatchedSnapshot, 1u);
}

void make_safety_event_record_stamps_header() {
    INF_TEST_CASE("make_safety_event_record_stamps_header");
    safety_api::SafetyEvent event{};
    event.code = 0x1234u;
    event.severity = safety_api::Severity::critical;
    event.timestamp = 0xCAFEBABEu;
    event.context = 0xDEADBEEFu;

    const auto record = unified_state_api::make_safety_event_record(event, 42u);

    INF_TEST_REQUIRE_EQ(record.header.abi_rev, unified_state_api::kUnifiedStateAbiRev);
    INF_TEST_REQUIRE(record.header.kind == unified_state_api::RecordKind::safety_event);
    INF_TEST_REQUIRE(record.header.origin == unified_state_api::RecordOrigin::core_watchdog);
    INF_TEST_REQUIRE_EQ(record.header.payload_size, sizeof(safety_api::SafetyEvent));
    INF_TEST_REQUIRE_EQ(record.header.sequence, 42u);
    INF_TEST_REQUIRE_EQ(record.header.timestamp, 0xCAFEBABEu);
    INF_TEST_REQUIRE_EQ(record.header.flags, unified_state_api::kUnifiedStateFlagNone);
    INF_TEST_REQUIRE_EQ(record.payload.safety_event.code, 0x1234u);
    INF_TEST_REQUIRE_EQ(record.payload.safety_event.context, 0xDEADBEEFu);
}

void make_safety_state_record_marks_latched_snapshot() {
    INF_TEST_CASE("make_safety_state_record_marks_latched_snapshot");
    safety_api::SafetyState state{};
    state.active_faults = 0xA5A5u;
    state.mode = safety_api::SafetyMode::derate;
    state.last_severity = static_cast<inf_esc_core::base::u8>(safety_api::Severity::critical);
    state.last_code = 0x77u;
    state.last_timestamp = 0x1000u;

    const auto record = unified_state_api::make_safety_state_record(state, 7u);

    INF_TEST_REQUIRE(record.header.kind == unified_state_api::RecordKind::safety_state);
    INF_TEST_REQUIRE(record.header.origin == unified_state_api::RecordOrigin::core_watchdog);
    INF_TEST_REQUIRE_EQ(record.header.payload_size, sizeof(safety_api::SafetyState));
    INF_TEST_REQUIRE_EQ(record.header.sequence, 7u);
    INF_TEST_REQUIRE_EQ(record.header.timestamp, 0x1000u);
    INF_TEST_REQUIRE_EQ(record.header.flags, unified_state_api::kUnifiedStateFlagLatchedSnapshot);
    INF_TEST_REQUIRE_EQ(record.payload.safety_state.active_faults, 0xA5A5u);
    INF_TEST_REQUIRE_EQ(record.payload.safety_state.last_code, 0x77u);
}

void make_motor_trace_record_uses_apply_tick_as_timestamp() {
    INF_TEST_CASE("make_motor_trace_record_uses_apply_tick_as_timestamp");
    trace_api::MotorTraceSample sample{};
    sample.tick_seq = 100u;
    sample.apply_tick = 0x4242u;
    sample.input_command_q15 = 12345u;
    sample.duty_q15 = 16384u;

    const auto record = unified_state_api::make_motor_trace_record(sample, 99u);

    INF_TEST_REQUIRE(record.header.kind == unified_state_api::RecordKind::motor_trace);
    INF_TEST_REQUIRE(record.header.origin == unified_state_api::RecordOrigin::core_motor_trace);
    INF_TEST_REQUIRE_EQ(record.header.payload_size, sizeof(trace_api::MotorTraceSample));
    INF_TEST_REQUIRE_EQ(record.header.sequence, 99u);
    INF_TEST_REQUIRE_EQ(record.header.timestamp, 0x4242u);
    INF_TEST_REQUIRE_EQ(record.payload.motor_trace.tick_seq, 100u);
    INF_TEST_REQUIRE_EQ(record.payload.motor_trace.input_command_q15, 12345u);
}

void decode_motor_trace_round_trips() {
    INF_TEST_CASE("decode_motor_trace_round_trips");
    trace_api::MotorTraceSample sample{};
    sample.tick_seq = 555u;
    sample.duty_q15 = 9999u;

    const auto record = unified_state_api::make_motor_trace_record(sample, 1u);

    trace_api::MotorTraceSample decoded{};
    INF_TEST_REQUIRE(unified_state_api::decode_motor_trace_record(record, decoded));
    INF_TEST_REQUIRE_EQ(decoded.tick_seq, 555u);
    INF_TEST_REQUIRE_EQ(decoded.duty_q15, 9999u);
}

void decode_motor_trace_rejects_wrong_kind() {
    INF_TEST_CASE("decode_motor_trace_rejects_wrong_kind");
    safety_api::SafetyEvent event{};
    event.code = 1u;
    const auto record = unified_state_api::make_safety_event_record(event, 1u);

    trace_api::MotorTraceSample decoded{};
    INF_TEST_REQUIRE(!unified_state_api::decode_motor_trace_record(record, decoded));
}

void decode_motor_trace_rejects_size_mismatch() {
    INF_TEST_CASE("decode_motor_trace_rejects_size_mismatch");
    trace_api::MotorTraceSample sample{};
    auto record = unified_state_api::make_motor_trace_record(sample, 1u);
    // Forge a wrong payload_size while keeping the kind.
    record.header.payload_size = static_cast<inf_esc_core::base::u16>(
        sizeof(trace_api::MotorTraceSample) - 1u);

    trace_api::MotorTraceSample decoded{};
    INF_TEST_REQUIRE(!unified_state_api::decode_motor_trace_record(record, decoded));
}

void capture_stats_value_init_is_zero() {
    INF_TEST_CASE("capture_stats_value_init_is_zero");
    capture_api::CaptureStats stats{};
    INF_TEST_REQUIRE_EQ(stats.capacity, 0u);
    INF_TEST_REQUIRE_EQ(stats.count, 0u);
    INF_TEST_REQUIRE_EQ(stats.drop_count, 0u);
    INF_TEST_REQUIRE_EQ(stats.total_written, 0u);
    INF_TEST_REQUIRE_EQ(stats.latest_sequence, 0u);
}

void validation_snapshot_value_init_is_clean() {
    INF_TEST_CASE("validation_snapshot_value_init_is_clean");
    validation_api::ValidationSnapshot snap{};
    INF_TEST_REQUIRE(snap.boot_stage == validation_api::BootStage::unknown);
    INF_TEST_REQUIRE(snap.reset_cause == validation_api::ResetCause::unknown);
    INF_TEST_REQUIRE_EQ(snap.snapshot_flags, 0u);
    INF_TEST_REQUIRE_EQ(snap.hardware_fault_flags, 0u);
    INF_TEST_REQUIRE_EQ(snap.capture_count, 0u);
    INF_TEST_REQUIRE_EQ(snap.capture_drop_count, 0u);
    INF_TEST_REQUIRE_EQ(snap.latest_event_sequence, 0u);
    INF_TEST_REQUIRE_EQ(snap.latest_state_sequence, 0u);
    INF_TEST_REQUIRE_EQ(snap.latest_motor_trace_sequence, 0u);
}

void boot_stage_values_are_pinned() {
    INF_TEST_CASE("boot_stage_values_are_pinned");
    INF_TEST_REQUIRE_EQ(static_cast<unsigned>(validation_api::BootStage::unknown), 0u);
    INF_TEST_REQUIRE_EQ(static_cast<unsigned>(validation_api::BootStage::inner_init), 1u);
    INF_TEST_REQUIRE_EQ(static_cast<unsigned>(validation_api::BootStage::runtime_ready), 2u);
    INF_TEST_REQUIRE_EQ(static_cast<unsigned>(validation_api::BootStage::runtime_active), 3u);
}

} // namespace

int main() {
    abi_layout_is_locked();
    enum_values_are_pinned();
    make_safety_event_record_stamps_header();
    make_safety_state_record_marks_latched_snapshot();
    make_motor_trace_record_uses_apply_tick_as_timestamp();
    decode_motor_trace_round_trips();
    decode_motor_trace_rejects_wrong_kind();
    decode_motor_trace_rejects_size_mismatch();
    capture_stats_value_init_is_zero();
    validation_snapshot_value_init_is_clean();
    boot_stage_values_are_pinned();
    INF_TEST_MAIN_RETURN();
}
