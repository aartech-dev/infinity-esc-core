/**
 * @file watchdog_loop.cpp
 * @brief Outer-loop watchdog implementation (Core).
 *
 * Responsibility:
 *  - Drain events from Safety, convert them into UnifiedState records,
 *    and push them to the selected sink.
 *  - Convert the latched SafetyState into a UnifiedState record and push
 *    it to the sink at the end of every tick.
 *  - Provide a generic publish path for non-watchdog producers (e.g. the
 *    motor trace unified_state sink).
 *
 * Concurrency: single producer (the outer-loop scheduler) for tick().
 * publish_record() is called from one producer per call site and is
 * synchronized with the watchdog tick by the host scheduler.
 *
 * Hot path: tick() runs at the outer-loop rate, far slower than the
 * inner loop. publish_record() may be called per inner tick by an inner
 * producer; it is a single sequence increment + one sink call.
 *
 * [placeholder-version: watchdog_loop.cpp v5]
 */

#include <inf_esc_core/init_registry/api_init_registry.hpp>
#include <inf_esc_core/loop/outer/watchdog/api_watchdog.hpp>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>

namespace safety_api = inf_esc_core::loop::common::safety::api;
namespace watchdog_api = inf_esc_core::loop::outer::watchdog::api;
namespace unified_state_api = inf_esc_core::loop::outer::watchdog::unified_state::api;

namespace {

inf_esc_core::base::u32 g_watchdog_record_sequence = 0;
bool g_watchdog_initialized = false;

inline inf_esc_core::base::u32 next_record_sequence() noexcept {
    ++g_watchdog_record_sequence;
    return g_watchdog_record_sequence;
}

// Watchdog owns sequence allocation and abi_rev stamping for every record
// that leaves through the sink. Any sequence the caller had set in the
// source record is intentionally overwritten so consumers see a single
// monotonic stream from the watchdog.
inline unified_state_api::UnifiedStateRecord sanitize_record(
    const unified_state_api::UnifiedStateRecord& source) noexcept {
    unified_state_api::UnifiedStateRecord sanitized = source;
    sanitized.header.abi_rev = unified_state_api::kUnifiedStateAbiRev;
    sanitized.header.sequence = next_record_sequence();
    return sanitized;
}

inline inf_esc_core::base::u8 publish_record_to_sink(
    const unified_state_api::UnifiedStateRecord& source) noexcept {
    if (!g_watchdog_initialized) {
        return 0u;
    }
    if (source.header.payload_size > unified_state_api::kUnifiedStatePayloadBytes) {
        return 0u;
    }

    const auto sanitized = sanitize_record(source);
    watchdog_api::detail::inf_esc_core_watchdog_sink_on_record(&sanitized);
    return 1u;
}

} // namespace

extern "C" {

void inf_esc_core_watchdog_init() noexcept {
    // Linker-pinned revision gate: invoking the noexcept rev_1 symbol
    // forces the sink TU to provide it at link time even with aggressive
    // LTO/DCE. Direct call replaces the older volatile-pointer trick.
    watchdog_api::detail::inf_esc_core_watchdog_sink_api_rev_1();

    g_watchdog_initialized = false;
    g_watchdog_record_sequence = 0;
    watchdog_api::detail::inf_esc_core_watchdog_sink_init();
    g_watchdog_initialized = true;
}

// Hardware-watchdog pet hook. Default is a no-op so Core-only Public
// Remora and Standard builds without a HW watchdog link cleanly; boards
// that provide an IWDG/WWDG ship a strong override of this symbol that
// reloads the register every outer-loop watchdog tick. Performance's
// board_reg_safety_watchdog.cpp is the canonical example (AT32F421
// IWDG, Task #33).
__attribute__((weak))
void inf_esc_engine_board_watchdog_pet() noexcept {}

// Board-overridable persistence hook (defined weak below).
void inf_esc_core_outer_persist_tick() noexcept;

void inf_esc_core_watchdog_tick(inf_esc_core::base::u32 max_events_per_tick) noexcept {
    // 0) HW WATCHDOG PET. First action on every outer-loop tick. The
    //    rest of this function reads the event ring + dispatches to the
    //    sink; if any of that hangs we want the IWDG to NOT have been
    //    petted yet so the MCU resets cleanly.
    inf_esc_engine_board_watchdog_pet();

    safety_api::SafetyEvent event{};
    inf_esc_core::base::u32 count = 0;

    // 1) DRAIN EVENTS
    while (safety_api::pop_event(event) != 0) {
        const auto record =
            unified_state_api::make_safety_event_record(event, next_record_sequence());
        watchdog_api::detail::inf_esc_core_watchdog_sink_on_record(&record);

        count++;
        if (max_events_per_tick > 0 && count >= max_events_per_tick) {
            break;
        }
    }

    // 2) PUSH LATCHED STATE
    safety_api::SafetyState state{};
    safety_api::get_state(state);
    const auto record =
        unified_state_api::make_safety_state_record(state, next_record_sequence());
    watchdog_api::detail::inf_esc_core_watchdog_sink_on_record(&record);

    // 3) PERSIST — move observability records into board-owned persistent
    //    storage (flash). Outer-loop only, so the inner loop never touches
    //    flash. Weak no-op by default; a board with a flash-log backend
    //    overrides it (see flash_log_remora.cpp).
    inf_esc_core_outer_persist_tick();
}

// Weak default: boards without persistent storage do nothing here.
[[gnu::weak]] void inf_esc_core_outer_persist_tick() noexcept {}

inf_esc_core::base::u8 inf_esc_core_watchdog_publish_record(
    const unified_state_api::UnifiedStateRecord* record) noexcept {
    if (!record) {
        return 0u;
    }
    return publish_record_to_sink(*record);
}

} // extern "C"

// v2.1.0 Phase 3.B-tail: watchdog_init migrated into init_list_v2.
// The wrapper calls the existing init and reports kOk; if the sink
// init fails in the future it can return kHardwareFault and the
// boot-fault gate will latch the inner loop in safe state.
namespace {
::inf_esc_core::init_registry::InitStatus watchdog_loop_init_v2() noexcept {
    inf_esc_core_watchdog_init();
    return ::inf_esc_core::init_registry::InitStatus::kOk;
}
}  // namespace

// Priority 10: must run before any subsystem that publishes
// UnifiedState records during its own init. runtime_config_publish_init
// (priority 70) is the load-bearing case — it calls publish_record
// inside publish_defaults, which is a silent no-op when
// g_watchdog_initialized is false.
INF_ESC_REGISTER_INIT_V2_PRIO(
    watchdog_loop_core,
    &watchdog_loop_init_v2,
    nullptr,
    ::inf_esc_core::init_registry::EntryKind::kCoreInit,
    /* capability_atom_id */ 0x4001u,
    /* exec_priority      */ 10u);
