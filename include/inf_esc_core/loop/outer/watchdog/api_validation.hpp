#pragma once
/*
 * @file api_validation.hpp
 * @brief Validation/debug snapshot adapter on top of Core UnifiedState.
 *
 * The adapter collects validator-friendly status from Core-owned sources:
 * - build/profile identity
 * - board identity
 * - boot stage marker
 * - latest retained UnifiedState records
 * - optional hardware fault bits when the active build exports them
 *
 * [placeholder-version: api_validation.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_trace.hpp>

namespace inf_esc_core::loop::outer::watchdog::validation::api {

    using base::u8;
    using base::u32;
    namespace safety_api = inf_esc_core::loop::common::safety::api;
    namespace trace_api = inf_esc_core::loop::inner::pipeline::motor::trace::api;

    enum class BootStage : u8 {
        unknown = 0,
        inner_init = 1,
        runtime_ready = 2,
        runtime_active = 3
    };

    enum class ResetCause : u8 {
        unknown = 0
    };

    static constexpr u32 kValidationSnapshotFlagCaptureActive = (1u << 0);
    static constexpr u32 kValidationSnapshotFlagLatestEventValid = (1u << 1);
    static constexpr u32 kValidationSnapshotFlagLatestStateValid = (1u << 2);
    static constexpr u32 kValidationSnapshotFlagLatestMotorTraceValid = (1u << 3);
    static constexpr u32 kValidationSnapshotFlagSafeStateActive = (1u << 4);
    static constexpr u32 kValidationSnapshotFlagHardwareFaultsValid = (1u << 5);

    static constexpr u32 kValidationHwFaultFlagBkinLatched = (1u << 0);
    static constexpr u32 kValidationHwFaultFlagGateActive = (1u << 1);

    struct ValidationIdentity {
        const char* build_profile = "";
        const char* board_name = "";
        const char* board_variant = "";
        const char* board_version = "";
        const char* mcu_family = "";

        u32 board_id = 0;
        u32 board_variant_id = 0;
        u32 mcu_id = 0;
    };

    struct ValidationSnapshot {
        ValidationIdentity identity{};
        BootStage boot_stage = BootStage::unknown;
        ResetCause reset_cause = ResetCause::unknown;

        u32 snapshot_flags = 0;
        u32 hardware_fault_flags = 0;

        u32 capture_count = 0;
        u32 capture_drop_count = 0;
        u32 capture_total_written = 0;
        u32 capture_latest_sequence = 0;

        u32 latest_event_sequence = 0;
        u32 latest_state_sequence = 0;
        u32 latest_motor_trace_sequence = 0;

        safety_api::SafetyEvent latest_watchdog_event{};
        safety_api::SafetyState latest_watchdog_state{};
        trace_api::MotorTraceSample latest_motor_trace{};
    };

    namespace detail {

        extern "C" {

        void inf_esc_core_validation_api_rev_1() noexcept;

        void inf_esc_core_validation_set_boot_stage(u8 stage) noexcept;

        void inf_esc_core_validation_collect_snapshot(ValidationSnapshot* out_snapshot) noexcept;

        } // extern "C"

    } // namespace detail

    inline void set_boot_stage(BootStage stage) noexcept {
        void (*volatile rev)() noexcept = &detail::inf_esc_core_validation_api_rev_1;
        (void)rev;
        detail::inf_esc_core_validation_set_boot_stage(static_cast<u8>(stage));
    }

    inline void collect_snapshot(ValidationSnapshot& out_snapshot) noexcept {
        void (*volatile rev)() noexcept = &detail::inf_esc_core_validation_api_rev_1;
        (void)rev;
        detail::inf_esc_core_validation_collect_snapshot(&out_snapshot);
    }

} // namespace inf_esc_core::loop::outer::watchdog::validation::api
