/**
 * @file watchdog_sink_capture.cpp
 * @brief Watchdog sink TU: Core capture ring buffer (outer-loop scope).
 *
 * Provides the unified watchdog sink C symbols defined in api_watchdog.hpp
 * by storing every record into the static ring buffer in
 * watchdog_capture.cpp. Stateless apart from that buffer.
 *
 * Hot-path role: on_record() runs from the outer-loop watchdog tick (and
 * occasionally from the inner-loop publish path); the store is a single
 * indexed copy and a counter bump.
 *
 * [placeholder-version: watchdog_sink_capture.cpp v2]
 */

#include <inf_esc_core/loop/outer/watchdog/api_watchdog.hpp>
#include <inf_esc_core/loop/outer/watchdog/detail/watchdog_capture_internal.hpp>

namespace capture_detail = inf_esc_core::loop::outer::watchdog::capture::detail;
namespace unified_state_api = inf_esc_core::loop::outer::watchdog::unified_state::api;

extern "C" {

void inf_esc_core_watchdog_sink_api_rev_1() noexcept {}

void inf_esc_core_watchdog_sink_init() noexcept {
    capture_detail::clear_capture();
}

void inf_esc_core_watchdog_sink_on_record(
    const unified_state_api::UnifiedStateRecord* record) noexcept {
    if (!record) {
        return;
    }
    capture_detail::store_record(*record);
}

} // extern "C"
