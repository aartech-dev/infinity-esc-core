#pragma once
/**
 * @file watchdog_capture_internal.hpp
 * @brief Internal helpers shared between the capture ring and its sink TU.
 *
 * Not a public Core API — intentionally placed under the detail/ subtree
 * so external consumers do not pick it up by accident. Bridges
 * watchdog_capture.cpp (the static ring buffer + stats) and
 * watchdog_sink_capture.cpp (the watchdog sink that feeds it) without
 * exposing the buffer to the rest of the codebase.
 *
 * Concurrency: both helpers must be called from the single capture
 * writer (the outer-loop watchdog tick / publish path). Readers go
 * through the public api_capture.hpp interface, never through these
 * symbols.
 *
 * [placeholder-version: watchdog_capture_internal.hpp v3]
 */

#include <inf_esc_core/loop/outer/watchdog/api_unified_state.hpp>

namespace inf_esc_core::loop::outer::watchdog::capture::detail {

    // Reset the capture ring and its stats counters. Called from the
    // sink's init path so a fresh sink selection starts from a clean
    // slate.
    void clear_capture() noexcept;

    // Append one UnifiedState record to the ring. Overwrite-oldest on
    // overflow; bumps drop_count when an existing slot is overwritten.
    void store_record(
        const inf_esc_core::loop::outer::watchdog::unified_state::api::UnifiedStateRecord&
            record) noexcept;

} // namespace inf_esc_core::loop::outer::watchdog::capture::detail
