#pragma once
/*
 * @file api_capture.hpp
 * @brief Capture API for the Core UnifiedState watchdog sink.
 *
 * The capture API exposes a fixed-size non-blocking ring buffer fed by the
 * selected `capture` watchdog sink. The API is always linkable from Core, but
 * records are only written when the active sink is `capture`.
 *
 * [placeholder-version: api_capture.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/outer/watchdog/api_unified_state.hpp>

namespace inf_esc_core::loop::outer::watchdog::capture::api {

    using base::u8;
    using base::u32;
    namespace unified_state_api = inf_esc_core::loop::outer::watchdog::unified_state::api;

    struct CaptureStats {
        u32 capacity = 0;
        u32 count = 0;
        u32 drop_count = 0;
        u32 total_written = 0;
        u32 latest_sequence = 0;
    };

    namespace detail {

        extern "C" {

        void inf_esc_core_watchdog_capture_api_rev_1() noexcept;

        void inf_esc_core_watchdog_capture_reset() noexcept;

        void inf_esc_core_watchdog_capture_get_stats(CaptureStats* out_stats) noexcept;

        u8 inf_esc_core_watchdog_capture_read(
            u32 index,
            unified_state_api::UnifiedStateRecord* out_record) noexcept;

        } // extern "C"

    } // namespace detail

    inline void reset() noexcept {
        void (*volatile rev)() noexcept = &detail::inf_esc_core_watchdog_capture_api_rev_1;
        (void)rev;
        detail::inf_esc_core_watchdog_capture_reset();
    }

    inline void get_stats(CaptureStats& out_stats) noexcept {
        void (*volatile rev)() noexcept = &detail::inf_esc_core_watchdog_capture_api_rev_1;
        (void)rev;
        detail::inf_esc_core_watchdog_capture_get_stats(&out_stats);
    }

    inline u8 read(u32 index, unified_state_api::UnifiedStateRecord& out_record) noexcept {
        void (*volatile rev)() noexcept = &detail::inf_esc_core_watchdog_capture_api_rev_1;
        (void)rev;
        return detail::inf_esc_core_watchdog_capture_read(index, &out_record);
    }

} // namespace inf_esc_core::loop::outer::watchdog::capture::api
