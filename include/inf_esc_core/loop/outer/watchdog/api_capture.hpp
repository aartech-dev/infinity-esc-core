#pragma once
/**
 * @file api_capture.hpp
 * @brief Capture API for the Core UnifiedState watchdog sink.
 *
 * Exposes a fixed-size non-blocking ring buffer fed by the selected
 * `capture` watchdog sink. The API is always linkable from Core, but
 * records are only written when the active sink is `capture`. The sink
 * itself overwrites the oldest entry on overflow; readers iterate from
 * oldest to newest with read(index).
 *
 * Concurrency: single writer (the capture sink, fed by the outer-loop
 * watchdog) and single reader (the validation/debug consumer). reset()
 * must be called from the writer side to keep the invariant.
 *
 * [placeholder-version: api_capture.hpp v2]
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

    static_assert(sizeof(CaptureStats) == 20,
        "CaptureStats ABI size must be 20 bytes; bump rev symbol on intentional change");
    static_assert(alignof(CaptureStats) == 4,
        "CaptureStats must be 4-byte aligned to match wire layout");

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
        // Linker-pinned revision gate: direct call replaces the older
        // volatile-pointer trick and survives LTO/DCE.
        detail::inf_esc_core_watchdog_capture_api_rev_1();
        detail::inf_esc_core_watchdog_capture_reset();
    }

    inline void get_stats(CaptureStats& out_stats) noexcept {
        detail::inf_esc_core_watchdog_capture_api_rev_1();
        detail::inf_esc_core_watchdog_capture_get_stats(&out_stats);
    }

    inline u8 read(u32 index, unified_state_api::UnifiedStateRecord& out_record) noexcept {
        detail::inf_esc_core_watchdog_capture_api_rev_1();
        return detail::inf_esc_core_watchdog_capture_read(index, &out_record);
    }

} // namespace inf_esc_core::loop::outer::watchdog::capture::api
