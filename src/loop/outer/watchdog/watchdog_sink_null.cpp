/**
 * @file watchdog_sink_null.cpp
 * @brief Bare baseline TU for the watchdog sink (Core, outer-loop scope).
 *
 * Selected by CMake when no record persistence is wanted (release build
 * without telemetry, host tests that do not need watchdog output).
 * Provides the unified watchdog sink C symbols defined in api_watchdog.hpp
 * by doing nothing.
 *
 * Hot-path role: this is NOT a no-op test fixture. When linked it runs on
 * the outer-loop watchdog tick path the same as any other sink; the empty
 * bodies are intentional, branchless and trivially inlined by the
 * compiler. Treat changes here with the same scrutiny as the other sink
 * TUs.
 *
 * Concurrency: stateless. Safe to call from the outer-loop producer.
 *
 * [placeholder-version: watchdog_sink_null.cpp v3]
 */

#include <inf_esc_core/loop/outer/watchdog/api_watchdog.hpp>

namespace unified_state_api = inf_esc_core::loop::outer::watchdog::unified_state::api;

extern "C" {

void inf_esc_core_watchdog_sink_api_rev_1() noexcept {}

void inf_esc_core_watchdog_sink_init() noexcept {}

void inf_esc_core_watchdog_sink_on_record(
    const unified_state_api::UnifiedStateRecord* /*record*/) noexcept {}

} // extern "C"
