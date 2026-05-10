/**
 * @file watchdog_validation.cpp
 * @brief Core validation / debug snapshot adapter (outer-loop scope).
 *
 * Implements the validation API: collects identity, boot stage, capture
 * ring stats, latest UnifiedState records and (optionally) hardware
 * fault bits into a single ValidationSnapshot for the diagnostic
 * consumer.
 *
 * Concurrency: collect_snapshot() iterates the capture ring concurrently
 * with the writer; transient inconsistencies near the head are
 * acceptable in this diagnostic context. set_boot_stage() is called once
 * per stage transition by the orchestrator.
 *
 * [placeholder-version: watchdog_validation.cpp v2]
 */

#include <inf_esc_core/loop/outer/watchdog/api_validation.hpp>

#include <inf_esc_core/board/board_api.hpp>
#include <inf_esc_core/loop/outer/watchdog/api_capture.hpp>
#include <inf_esc_core/loop/outer/watchdog/api_unified_state.hpp>

#if defined(INF_ESC_CORE_ENABLE_SAFETY_DETECTORS) && INF_ESC_CORE_ENABLE_SAFETY_DETECTORS
#include <inf_esc_core/loop/common/safety/api_platform_faults.hpp>
#endif

#ifndef INF_ESC_CORE_VALIDATION_BUILD_PROFILE_NAME
#define INF_ESC_CORE_VALIDATION_BUILD_PROFILE_NAME "Unknown"
#endif

#ifndef INF_ESC_CORE_WATCHDOG_CAPTURE_ACTIVE
#define INF_ESC_CORE_WATCHDOG_CAPTURE_ACTIVE 0
#endif

namespace validation_api = inf_esc_core::loop::outer::watchdog::validation::api;
namespace board_api = inf_esc_core::board::api;
namespace capture_api = inf_esc_core::loop::outer::watchdog::capture::api;
namespace unified_state_api = inf_esc_core::loop::outer::watchdog::unified_state::api;
namespace safety_api = inf_esc_core::loop::common::safety::api;
namespace trace_api = inf_esc_core::loop::inner::pipeline::motor::trace::api;

namespace {

static validation_api::BootStage g_boot_stage = validation_api::BootStage::unknown;

inline validation_api::ValidationIdentity collect_identity() noexcept {
    const board_api::BoardStaticInfo board = board_api::info();

    validation_api::ValidationIdentity identity{};
    identity.build_profile = INF_ESC_CORE_VALIDATION_BUILD_PROFILE_NAME;
    identity.board_name = board.board_name ? board.board_name : "";
    identity.board_variant = board.board_variant ? board.board_variant : "";
    identity.board_version = board.board_version ? board.board_version : "";
    identity.mcu_family = board.mcu_family ? board.mcu_family : "";
    identity.board_id = board.board_id;
    identity.board_variant_id = board.board_variant_id;
    identity.mcu_id = board.mcu_id;
    return identity;
}

inline validation_api::u32 collect_hardware_fault_flags(
    validation_api::u32& snapshot_flags) noexcept {
    validation_api::u32 flags = 0u;

#if defined(INF_ESC_CORE_ENABLE_SAFETY_DETECTORS) && INF_ESC_CORE_ENABLE_SAFETY_DETECTORS
    // Linker-pinned revision gate for the platform faults HAL: direct
    // call replaces the older volatile-pointer trick and survives LTO/DCE.
    inf_esc_core_hal_faults_api_rev_1();

    snapshot_flags |= validation_api::kValidationSnapshotFlagHardwareFaultsValid;

    if (inf_esc_core_hal_fault_bkin_latched() != 0u) {
        flags |= validation_api::kValidationHwFaultFlagBkinLatched;
    }
    if (inf_esc_core_hal_fault_gate_active() != 0u) {
        flags |= validation_api::kValidationHwFaultFlagGateActive;
    }
#endif

    return flags;
}

inline void scan_capture_records(validation_api::ValidationSnapshot& snapshot) noexcept {
    capture_api::CaptureStats stats{};
    capture_api::get_stats(stats);

    snapshot.capture_count = stats.count;
    snapshot.capture_drop_count = stats.drop_count;
    snapshot.capture_total_written = stats.total_written;
    snapshot.capture_latest_sequence = stats.latest_sequence;

#if INF_ESC_CORE_WATCHDOG_CAPTURE_ACTIVE
    snapshot.snapshot_flags |= validation_api::kValidationSnapshotFlagCaptureActive;
#endif

    for (capture_api::u32 i = 0u; i < stats.count; ++i) {
        unified_state_api::UnifiedStateRecord record{};
        if (capture_api::read(i, record) == 0u) {
            continue;
        }

        if (record.header.kind == unified_state_api::RecordKind::safety_event
            && record.header.payload_size == sizeof(safety_api::SafetyEvent)) {
            snapshot.latest_watchdog_event = record.payload.safety_event;
            snapshot.latest_event_sequence = record.header.sequence;
            snapshot.snapshot_flags |= validation_api::kValidationSnapshotFlagLatestEventValid;
            continue;
        }

        if (record.header.kind == unified_state_api::RecordKind::safety_state
            && record.header.payload_size == sizeof(safety_api::SafetyState)) {
            snapshot.latest_watchdog_state = record.payload.safety_state;
            snapshot.latest_state_sequence = record.header.sequence;
            snapshot.snapshot_flags |= validation_api::kValidationSnapshotFlagLatestStateValid;
            if (snapshot.latest_watchdog_state.active_faults != 0u
                || snapshot.latest_watchdog_state.mode != safety_api::SafetyMode::ok) {
                snapshot.snapshot_flags |= validation_api::kValidationSnapshotFlagSafeStateActive;
            }
            continue;
        }

        trace_api::MotorTraceSample sample{};
        if (unified_state_api::decode_motor_trace_record(record, sample)) {
            snapshot.latest_motor_trace = sample;
            snapshot.latest_motor_trace_sequence = record.header.sequence;
            snapshot.snapshot_flags |= validation_api::kValidationSnapshotFlagLatestMotorTraceValid;
        }
    }
}

} // namespace

extern "C" {

void inf_esc_core_validation_api_rev_1() noexcept {}

void inf_esc_core_validation_set_boot_stage(validation_api::u8 stage) noexcept {
    switch (static_cast<validation_api::BootStage>(stage)) {
        case validation_api::BootStage::unknown:
        case validation_api::BootStage::inner_init:
        case validation_api::BootStage::runtime_ready:
        case validation_api::BootStage::runtime_active:
            g_boot_stage = static_cast<validation_api::BootStage>(stage);
            break;
        default:
            g_boot_stage = validation_api::BootStage::unknown;
            break;
    }
}

void inf_esc_core_validation_collect_snapshot(
    validation_api::ValidationSnapshot* out_snapshot) noexcept {
    if (!out_snapshot) {
        return;
    }

    validation_api::ValidationSnapshot snapshot{};
    snapshot.identity = collect_identity();
    snapshot.boot_stage = g_boot_stage;
    snapshot.reset_cause = validation_api::ResetCause::unknown;
    snapshot.hardware_fault_flags = collect_hardware_fault_flags(snapshot.snapshot_flags);
    scan_capture_records(snapshot);

    *out_snapshot = snapshot;
}

} // extern "C"
