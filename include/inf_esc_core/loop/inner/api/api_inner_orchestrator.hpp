#pragma once
/**
 * @file api_inner_orchestrator.hpp
 * @brief Top-level inner loop orchestration contract (Core).
 *
 * Orchestrates per tick:
 *   - ADC raw input snapshot collection (common infra)
 *   - Optional safety detectors (vbus window, hardware trips)
 *   - Safety pre-check and commit
 *   - Motor pipeline tick (downstream)
 *   - Optional ADC output pipeline tick (stub in Core, real in an
 *     external provider)
 *   - Optional outer watchdog tick (drains safety events into the
 *     selected sink)
 *
 * Concurrency: single producer (high-priority context). All TU-local
 * statics in inner_orchestrator.cpp are mutated only from the orchestrator
 * tick path. Re-init is supported through inner_orchestrator_init for
 * fault-recovery and host-test reset; the lazy startup gate for the motor
 * pipeline is also reset there.
 *
 * This header avoids standard library types.
 *
 * [placeholder-version: api_inner_orchestrator.hpp v2]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::loop::inner::api {

    extern "C" {

    /**
     * @brief Link-time revision gate for this header contract.
     *
     * Backend TU must define this exact symbol.
     */
    void inf_esc_core_inner_orchestrator_api_rev_1() noexcept;

    /**
     * @brief Initialize inner orchestration dependencies.
     *
     * Must be called once before any tick, and again before every
     * fault-recovery resumption that wants a clean orchestrator state
     * (resets the inner tick counter and the lazy startup gate).
     */
    void inf_esc_core_inner_orchestrator_init() noexcept;

    /**
     * @brief Execute one inner tick.
     *
     * Intended to be called from a high-priority context. If the
     * orchestrator has not been initialised, the call is a safe no-op
     * (returns without touching the motor pipeline so the hardware
     * stays in its default safe state).
     */
    void inf_esc_core_inner_orchestrator_tick() noexcept;

    } // extern "C"

    inline void init() noexcept {
        // Linker-pinned revision gate: invoking the noexcept rev_1 symbol
        // forces it to be required at link time even with aggressive
        // LTO/DCE; a missing or mismatched orchestrator backend fails
        // to link instead of producing UB at runtime.
        inf_esc_core_inner_orchestrator_api_rev_1();
        inf_esc_core_inner_orchestrator_init();
    }

    inline void tick() noexcept {
        inf_esc_core_inner_orchestrator_tick();
    }

} // namespace inf_esc_core::loop::inner::api
