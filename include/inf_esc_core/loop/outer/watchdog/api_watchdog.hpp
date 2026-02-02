#pragma once
/*
 * @file api_watchdog.hpp
 * @brief Outer loop Watchdog contract (Core).
 *
 * Watchdog drains Safety events and standardizes them into a UnifiedState stream.
 * Sink/policy is selected at build time by linking exactly one watchdog sink TU.
 *
 * [placeholder-version: api_watchdog.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>

namespace inf_esc_core::loop::outer::watchdog::api {

    using base::u8;
    using base::u32;

    // Sink contract - must be provided by the selected sink TU.
    namespace detail {

        extern "C" {

        void inf_esc_core_watchdog_sink_api_rev_1() noexcept;

        void inf_esc_core_watchdog_sink_init() noexcept;

        void inf_esc_core_watchdog_sink_on_event(
            const inf_esc_core::loop::common::safety::api::SafetyEvent* e) noexcept;

        void inf_esc_core_watchdog_sink_on_state(
            const inf_esc_core::loop::common::safety::api::SafetyState* s) noexcept;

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

} // namespace inf_esc_core::loop::outer::watchdog::api
