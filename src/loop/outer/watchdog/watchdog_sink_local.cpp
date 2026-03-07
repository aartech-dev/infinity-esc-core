/*
* @file watchdog_sink_local.cpp
 * @brief Watchdog sink: local storage wrapper (Core).
 *
 * This TU adapts Core-owned UnifiedState records to the legacy platform watchdog
 * HAL ABI implemented by the board/MCU repo.
 * No standard library types are used.
 *
 * [placeholder-version: watchdog_sink_local.cpp v4]
 */

#include <inf_esc_core/loop/outer/watchdog/api_watchdog.hpp>

namespace unified_state_api = inf_esc_core::loop::outer::watchdog::unified_state::api;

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

void inf_esc_core_watchdog_sink_on_record(
    const unified_state_api::UnifiedStateRecord* record) noexcept {
    if (!record) {
        return;
    }

    switch (record->header.kind) {
        case unified_state_api::RecordKind::safety_event:
            inf_esc_core_hal_watchdog_store_event(&record->payload.safety_event);
            break;
        case unified_state_api::RecordKind::safety_state:
            inf_esc_core_hal_watchdog_store_state(&record->payload.safety_state);
            break;
        default:
            // Legacy local HAL ABI only understands the Core safety records for now.
            break;
    }
}

} // extern "C"
