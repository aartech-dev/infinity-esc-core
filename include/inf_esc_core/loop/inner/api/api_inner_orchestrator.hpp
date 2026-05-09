#pragma once
/*
 * @file api_inner_orchestrator.hpp
 * @brief Top-level inner loop orchestration contract (Core).
 *
 * Orchestrates:
 * - ADC raw input snapshot collection (common infra)
 * - Safety pre-check and commit
 * - Motor pipeline tick (downstream)
 * - Optional ADC output pipeline tick (stub in Core, real in an external provider)
 *
 * This header avoids standard library types.
 *
 * [placeholder-version: api_inner_orchestrator.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::loop::inner::api {

    /**
     * @brief Initialize inner orchestration dependencies.
     *
     * Must be called once before ticks.
     */
    extern "C" void inf_esc_core_inner_orchestrator_init() noexcept;

    /**
     * @brief Execute one inner tick.
     *
     * This is intended to be called from a high-priority context.
     */
    extern "C" void inf_esc_core_inner_orchestrator_tick() noexcept;

} // namespace inf_esc_core::loop::inner::api
