/*
* @file watchdog_loop.cpp
 * @brief Watchdog loop implementation (Core).
 *
 * Responsibility:
 * - Drain events from Safety and push to the selected sink.
 * - Push latched SafetyState to the sink.
 *
 * [placeholder-version: watchdog_loop.cpp v1]
 */

#include <inf_esc_core/loop/outer/watchdog/api_watchdog.hpp>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>

namespace safety_api = inf_esc_core::loop::common::safety::api;
namespace watchdog_api = inf_esc_core::loop::outer::watchdog::api;

extern "C" {

void inf_esc_core_watchdog_init() noexcept {
    // Strong reference to the sink revision symbol.
    volatile void (*rev)() noexcept = &watchdog_api::detail::inf_esc_core_watchdog_sink_api_rev_1;
    (void)rev;

    watchdog_api::detail::inf_esc_core_watchdog_sink_init();
}

void inf_esc_core_watchdog_tick(inf_esc_core::base::u32 max_events_per_tick) noexcept {
    safety_api::SafetyEvent event{};
    inf_esc_core::base::u32 count = 0;

    // 1) DRAIN EVENTS
    while (safety_api::pop_event(event) != 0) {
        watchdog_api::detail::inf_esc_core_watchdog_sink_on_event(&event);

        count++;
        if (max_events_per_tick > 0 && count >= max_events_per_tick) {
            break;
        }
    }

    // 2) PUSH LATCHED STATE
    safety_api::SafetyState state{};
    safety_api::get_state(state);
    watchdog_api::detail::inf_esc_core_watchdog_sink_on_state(&state);
}

} // extern "C"
