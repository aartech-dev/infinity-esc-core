/*
* @file watchdog_sink_null.cpp
 * @brief Watchdog sink: /dev/null (Core).
 *
 * [placeholder-version: watchdog_sink_null.cpp v1]
 */

#include <inf_esc_core/loop/outer/watchdog/api_watchdog.hpp>

extern "C" {

void inf_esc_core_watchdog_sink_api_rev_1() noexcept {}

void inf_esc_core_watchdog_sink_init() noexcept {}

void inf_esc_core_watchdog_sink_on_event(
    const inf_esc_core::loop::common::safety::api::SafetyEvent* /*e*/) noexcept {}

void inf_esc_core_watchdog_sink_on_state(
    const inf_esc_core::loop::common::safety::api::SafetyState* /*s*/) noexcept {}

} // extern "C"
