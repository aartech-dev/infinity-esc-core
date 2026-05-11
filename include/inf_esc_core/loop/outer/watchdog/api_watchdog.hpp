#pragma once
/**
 * @file api_watchdog.hpp
 * @brief Outer-loop / outer-ring Watchdog contract (Core).
 *
 * The watchdog drains Safety events from the inner-loop side, converts
 * them into UnifiedState records owned by Core, and forwards that stream
 * to the selected sink TU (local / null / capture / external).
 *
 * Three layers in one header:
 *  - detail::  declares the sink ABI; exactly one sink TU must be linked
 *              to provide the unified `inf_esc_core_watchdog_sink_*`
 *              symbols. Selected by CMake.
 *  - loop::    drives the outer-loop init + tick path that the host
 *              scheduler calls.
 *  - publish:: opens a generic UnifiedState publish path for non-watchdog
 *              producers (e.g. the motor trace unified_state sink). Core
 *              still owns sequence allocation and sink dispatch.
 *
 * Concurrency: the watchdog loop is a single producer for the sink. The
 * publish path is also single-producer per call site; multiple producers
 * are serialized by the sink itself if they share one.
 *
 * Hot path: tick() runs at the outer-loop rate (much slower than the
 * inner loop). publish_record() may run on the inner-loop tick when an
 * inner producer (e.g. motor trace) emits a UnifiedState record.
 *
 * [placeholder-version: api_watchdog.hpp v4]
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
