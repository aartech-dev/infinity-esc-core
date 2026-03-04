#pragma once
/*
 * @file api_apply_actuation.hpp
 * @brief Board/MCU-side ABI contract for applying ActuationFrame.
 *
 * Implemented by board/MCU repos. Core does not include HAL or registers.
 *
 * [placeholder-version: api_apply_actuation.hpp v6]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_actuation.hpp>

#if !defined(INF_ESC_PLATFORM_HAL)
#error "INF_ESC_PLATFORM_HAL must be defined for Core HAL ABI."
#endif

namespace inf_esc_core::loop::inner::api {

    namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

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
