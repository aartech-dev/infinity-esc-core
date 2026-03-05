/*
* @file watchdog_sink_local.cpp
 * @brief Watchdog sink: local storage wrapper (Core).
 *
 * This TU delegates storage to a platform ABI implemented by the board/MCU repo.
 * No standard library types are used.
 *
 * [placeholder-version: watchdog_sink_local.cpp v3]
 */

#include <inf_esc_core/loop/outer/watchdog/api_watchdog.hpp>

// Platform ABI for storage (Implemented by board/MCU repo).
extern "C" {
void inf_esc_core_hal_watchdog_api_rev_1() noexcept;

void inf_esc_core_hal_watchdog_init() noexcept;

void inf_esc_core_hal_watchdog_store_event(
    const inf_esc_core::loop::common::safety::api::SafetyEvent* e) noexcept;

void inf_esc_core_hal_watchdog_store_state(
    const inf_esc_core::loop::common::safety::api::SafetyState* s) noexcept;
}

extern "C" {

void inf_esc_core_watchdog_sink_api_rev_1() noexcept {}

void inf_esc_core_watchdog_sink_init() noexcept {
    void (*volatile rev)() noexcept = &inf_esc_core_hal_watchdog_api_rev_1;
    (void)rev;
    inf_esc_core_hal_watchdog_init();
}

void inf_esc_core_watchdog_sink_on_event(
    const inf_esc_core::loop::common::safety::api::SafetyEvent* e) noexcept {
    if (!e) {
        return;
    }
    inf_esc_core_hal_watchdog_store_event(e);
}

void inf_esc_core_watchdog_sink_on_state(
    const inf_esc_core::loop::common::safety::api::SafetyState* s) noexcept {
    if (!s) {
        return;
    }
    inf_esc_core_hal_watchdog_store_state(s);
}

} // extern "C"
