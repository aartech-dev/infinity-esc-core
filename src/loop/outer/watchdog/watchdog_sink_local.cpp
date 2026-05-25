/**
 * @file watchdog_sink_local.cpp
 * @brief Watchdog sink TU: local platform storage (Core).
 *
 * Adapts Core-owned UnifiedState records to the platform watchdog HAL
 * ABI implemented by the board / MCU repo. Stateless apart from the
 * platform layer's own storage state. No standard library types.
 *
 * Concurrency: single producer (the outer-loop watchdog). The platform
 * layer is responsible for any locking / DMA state.
 *
 * Hot-path role: on_record() runs once per record on the watchdog tick
 * path; the kind dispatch is one switch and one direct HAL call.
 *
 * [placeholder-version: watchdog_sink_local.cpp v5]
 */

#include <inf_esc_core/init_registry/api_init_registry.hpp>
#include <inf_esc_core/loop/outer/watchdog/api_watchdog.hpp>

namespace unified_state_api = inf_esc_core::loop::outer::watchdog::unified_state::api;

// Platform ABI for storage (implemented by the board / MCU repo).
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
    // Linker-pinned revision gate for the platform HAL: direct call
    // replaces the older volatile-pointer trick and survives LTO/DCE.
    inf_esc_core_hal_watchdog_api_rev_1();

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
            // The local HAL ABI only persists the Core safety records.
            // Other kinds (motor_trace, external_extension) are dropped.
            break;
    }
}

} // extern "C"

namespace {
::inf_esc_core::init_registry::InitStatus watchdog_sink_init_v2() noexcept {
    inf_esc_core_watchdog_sink_init();
    return ::inf_esc_core::init_registry::InitStatus::kOk;
}
}  // namespace

INF_ESC_REGISTER_INIT_V2_PRIO(
    watchdog_sink_local_core,
    &watchdog_sink_init_v2,
    nullptr,
    ::inf_esc_core::init_registry::EntryKind::kCoreInit,
    /* capability_atom_id */ 0x5004u,
    /* exec_priority      */ 5u);
