#pragma once
/*
 * @file api_apply_actuation.hpp
 * @brief Board/MCU-side ABI contract for applying ActuationFrame.
 *
 * Implemented by board/MCU repos. Core does not include HAL or registers.
 *
 * [placeholder-version: api_apply_actuation.hpp v3]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_actuation.hpp>

namespace inf_esc_core::loop::inner::api {

    namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

    extern "C" {

    /**
     * @brief Apply actuation to hardware.
     *
     * Board/MCU repo must implement this for firmware builds.
     * Host builds will use a Core-provided stub TU.
     */
    void inf_esc_board_apply_actuation(const motor_api::ActuationFrame* frame) noexcept;

    } // extern "C"

} // namespace inf_esc_core::loop::inner::api
