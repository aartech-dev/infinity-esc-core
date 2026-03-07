/*
* @file watchdog_sink_null.cpp
 * @brief Watchdog sink: /dev/null (Core).
 *
 * [placeholder-version: watchdog_sink_null.cpp v2]
 */

#include <inf_esc_core/loop/outer/watchdog/api_watchdog.hpp>

namespace unified_state_api = inf_esc_core::loop::outer::watchdog::unified_state::api;

extern "C" {

void inf_esc_core_watchdog_sink_api_rev_1() noexcept {}

void inf_esc_core_watchdog_sink_init() noexcept {}

void inf_esc_core_watchdog_sink_on_record(
    const unified_state_api::UnifiedStateRecord* /*record*/) noexcept {}

} // extern "C"
