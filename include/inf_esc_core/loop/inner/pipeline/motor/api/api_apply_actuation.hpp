#pragma once
/*
 * @file api_apply_actuation.hpp
 * @brief Unified actuation-apply contract for the motor pipeline (Core).
 *
 * The motor pipeline calls the unified Core symbol below. Selection happens via
 * a dedicated TU:
 * - default platform TU forwards to the legacy board HAL symbol
 * - host stub TU is used on host builds
 * - an external provider may override the unified TU without changing Core call sites
 *
 * The legacy board HAL symbol is still declared here because public board repos
 * implement it directly.
 *
 * [placeholder-version: api_apply_actuation.hpp v7]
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
        if (!frame) {
            return;
        }

        void (*volatile rev)() noexcept = &detail::inf_esc_core_apply_actuation_api_rev_1;
        (void)rev;
        detail::inf_esc_core_apply_actuation(frame);
    }

    extern "C" {

    /**
     * @brief Apply actuation to hardware.
     *
     * Board/MCU repo must implement this for firmware builds.
     * Host builds will use a Core-provided stub TU.
     *
     * ActuationFrame v6 may carry optional blend payload in addition to
     * mode/phase/duty_q15. Board backends that do not support blend may ignore
     * blend extension fields when corresponding flags are not used.
     */
    void inf_esc_core_hal_apply_actuation(const motor_api::ActuationFrame* frame) noexcept;

    } // extern "C"

} // namespace inf_esc_core::loop::inner::api
