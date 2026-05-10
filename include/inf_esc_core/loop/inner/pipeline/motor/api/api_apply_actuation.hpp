#pragma once
/**
 * @file api_apply_actuation.hpp
 * @brief Unified actuation-apply contract for the motor pipeline (Core).
 *
 * The motor pipeline calls the unified Core symbol below. Selection is
 * done in a dedicated TU:
 *   - default platform TU forwards to the legacy board HAL symbol
 *   - host stub TU is used on host builds
 *   - an external provider may override the unified TU without touching
 *     Core call sites
 *
 * The legacy board HAL symbol is also declared here because public board
 * repos implement it directly. The HAL-side rev_1 gate is pinned at link
 * time by the unified TU on its first call so a missing or mismatched
 * board HAL fails to link instead of producing UB at runtime.
 *
 * [placeholder-version: api_apply_actuation.hpp v8]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_actuation.hpp>

#if !defined(INF_ESC_PLATFORM_HAL)
#error "INF_ESC_PLATFORM_HAL must be defined for Core HAL ABI."
#endif

namespace inf_esc_core::loop::inner::api {

    namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

    namespace detail {

        extern "C" {

        // Link-time revision gate for the unified apply-actuation contract.
        void inf_esc_core_apply_actuation_api_rev_1() noexcept;

        // Unified apply-actuation entry used by the motor pipeline.
        void inf_esc_core_apply_actuation(const motor_api::ActuationFrame* frame) noexcept;

        } // extern "C"

    } // namespace detail

    inline void apply_actuation(const motor_api::ActuationFrame* frame) noexcept {
        // Linker-pinned revision gate: invoking the noexcept rev_1 symbol
        // forces it to be required at link time even with aggressive
        // LTO/DCE; a missing or mismatched apply-actuation backend fails
        // to link instead of producing UB at runtime. The detail entry
        // below performs the NULL check, so the wrapper does not double
        // it.
        detail::inf_esc_core_apply_actuation_api_rev_1();
        detail::inf_esc_core_apply_actuation(frame);
    }

    extern "C" {

    /**
     * @brief Link-time revision gate for the platform apply-actuation HAL.
     *
     * Board / MCU repo must define this symbol. The Core platform TU pins
     * it at link time on its first apply call so a missing or mismatched
     * board HAL fails to link instead of producing UB at runtime.
     */
    void inf_esc_core_hal_apply_actuation_api_rev_1() noexcept;

    /**
     * @brief Apply actuation to hardware.
     *
     * Board / MCU repo must implement this for firmware builds. Host
     * builds use a Core-provided stub TU; tests use the test-side mock.
     *
     * ActuationFrame v6 may carry an optional blend payload in addition
     * to mode / phase / duty_q15. Board backends that do not support
     * blend may ignore the extension fields when the corresponding flags
     * are not set.
     */
    void inf_esc_core_hal_apply_actuation(const motor_api::ActuationFrame* frame) noexcept;

    } // extern "C"

} // namespace inf_esc_core::loop::inner::api
