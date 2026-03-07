#pragma once
/*
 * @file api_watchdog.hpp
 * @brief Outer loop Watchdog contract (Core).
 *
 * Watchdog drains Safety events, converts them into UnifiedState records owned by
 * Core, and forwards that stream to the selected sink TU.
 * Sink/policy is selected at build time by linking exactly one watchdog sink TU.
 *
 * [placeholder-version: api_watchdog.hpp v3]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/loop/outer/watchdog/api_unified_state.hpp>

namespace inf_esc_core::loop::outer::watchdog::api {

    using base::u8;
    using base::u32;

    // Sink contract - must be provided by the selected sink TU.
    namespace detail {

        extern "C" {

        void inf_esc_core_watchdog_sink_api_rev_1() noexcept;

        void inf_esc_core_watchdog_sink_init() noexcept;

        void inf_esc_core_watchdog_sink_on_record(
            const inf_esc_core::loop::outer::watchdog::unified_state::api::UnifiedStateRecord*
                record) noexcept;

        } // extern "C"

    } // namespace detail

    // Watchdog loop contract.
    namespace loop {

        extern "C" {

        void inf_esc_core_watchdog_init() noexcept;

        // Outer loop tick. Drains up to max_events_per_tick events (0 means drain all).
        void inf_esc_core_watchdog_tick(u32 max_events_per_tick) noexcept;

        } // extern "C"

    } // namespace loop

    // Generic UnifiedState publish path for non-watchdog producers.
    // Core still owns sequence allocation and sink dispatch.
    namespace publish {

        extern "C" {

        u8 inf_esc_core_watchdog_publish_record(
            const inf_esc_core::loop::outer::watchdog::unified_state::api::UnifiedStateRecord*
                record) noexcept;

        } // extern "C"

        inline u8 publish_record(
            const inf_esc_core::loop::outer::watchdog::unified_state::api::UnifiedStateRecord&
                record) noexcept {
            return inf_esc_core_watchdog_publish_record(&record);
        }

    } // namespace publish

} // namespace inf_esc_core::loop::outer::watchdog::api
