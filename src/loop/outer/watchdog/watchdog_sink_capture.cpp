/*
 * @file watchdog_sink_capture.cpp
 * @brief Watchdog sink: Core capture ring buffer.
 *
 * [placeholder-version: watchdog_sink_capture.cpp v1]
 */

#include <inf_esc_core/loop/outer/watchdog/api_watchdog.hpp>

#include "watchdog_capture_internal.hpp"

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
