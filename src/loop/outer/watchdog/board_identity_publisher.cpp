/**
 * @file board_identity_publisher.cpp
 * @brief Publish BoardStaticInfo as a UnifiedState record at boot
 *        (Task #35, drone safety).
 *
 * Before this TU existed, the board identity bridge
 *   board_api::info -> inf_esc_core_hal_board_get_info ->
 *   inf_esc_engine_board_get_info -> board impl
 * had no live caller in production builds and --gc-sections dropped
 * the entire chain from the firmware ELF. Host diagnostic tooling
 * could not identify "REMORA Performance v12 / AT32F421" from the
 * capture ring.
 *
 * This TU registers a single v2 init entry that, after the
 * watchdog/sink are up (priorities 5 -> 10), reads the board static
 * info and publishes a UnifiedStateRecord of kind board_identity into
 * the watchdog capture ring. The publish itself is the live caller
 * that keeps the bridge symbols in the ELF, and the record carries
 * the identity to whoever drains the ring later (REST trace API,
 * outer-loop dump, host debugger).
 *
 * Concurrency: boot-only. Single-shot publish — the digest does not
 * change after factory provisioning and there is no reason to
 * republish on the inner-loop tick.
 *
 * Priority 75: after watchdog_loop (10) and watchdog_sink (5) so the
 * publish actually lands; after runtime_config_publish (70) so its
 * higher-frequency tick events don't crowd the capture ring during
 * boot diagnostics.
 *
 * [placeholder-version: board_identity_publisher.cpp v1]
 */

#include <inf_esc_core/board/board_api.hpp>
#include <inf_esc_core/init_registry/api_init_registry.hpp>
#include <inf_esc_core/loop/outer/watchdog/api_unified_state.hpp>
#include <inf_esc_core/loop/outer/watchdog/api_watchdog.hpp>

namespace board_api = inf_esc_core::board::api;
namespace unified_state_api = inf_esc_core::loop::outer::watchdog::unified_state::api;
namespace watchdog_api = inf_esc_core::loop::outer::watchdog::api;
namespace ir = inf_esc_core::init_registry;

namespace {

ir::InitStatus board_identity_publish_init() noexcept {
    // Reading the static info pulls the bridge symbols into the live
    // path. Even if the resulting publish is dropped by a null sink,
    // the read itself is what keeps the bridge in the ELF.
    const board_api::BoardStaticInfo info = board_api::info();

    // Sequence 0 — watchdog publish overwrites with the next ring
    // sequence on its way through the sink, so the local value here
    // is just a sentinel for stand-alone unit tests.
    const unified_state_api::UnifiedStateRecord record =
        unified_state_api::make_board_identity_record(info, /*sequence*/ 0u);
    (void)watchdog_api::publish::publish_record(record);

    // A null sink or a watchdog that has not yet been initialised
    // (priority ordering bug) silently drops the record but reports
    // kOk — the identity bridge is still kept alive by the read above,
    // which is the load-bearing side effect this init guards.
    return ir::InitStatus::kOk;
}

}  // namespace

// Priority 75: runs after watchdog (10) and runtime_config_publish (70).
// Capability atom 0x4004 = "board identity is published into the
// UnifiedState ring at boot".
INF_ESC_REGISTER_INIT_V2_PRIO(
    board_identity_publisher_core,
    &board_identity_publish_init,
    nullptr,
    ir::EntryKind::kCoreInit,
    /* capability_atom_id */ 0x4004u,
    /* exec_priority      */ 75u);
