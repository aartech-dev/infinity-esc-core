#pragma once
/*
 * @file api_inner_loop.hpp
 * @brief Minimal inner loop ABI for stepping motor pipeline.
 *
 * This is a "pure" Core entry point: it consumes snapshots and produces actuation.
 *
 * [placeholder-version: api_inner_loop.hpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>

namespace inf_esc_core::loop::inner::api {

    using motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

    extern "C" {

    /**
     * @brief Initialize inner loop subsystems (motor scheme, etc.).
     */
    void inf_esc_core_inner_init() noexcept;

    /**
     * @brief One deterministic inner-loop tick for motor pipeline.
     *
     * Inputs are snapshots prepared by inner loop owner. This keeps Core free of
     * direct dependencies on input/sensors backends until those modules exist.
     *
     * The function:
     * - calls motor scheme
     * - calls inf_esc_board_apply_actuation(frame)
     *
     * @return The ActuationFrame produced by the scheme (copied to *out_frame if provided).
     */
    void inf_esc_core_inner_tick_motor(
        const motor_api::InputSnapshot* in,
        const motor_api::SensorsSnapshot* s,
        const motor_api::ControlSnapshot* c,
        motor_api::ActuationFrame* out_frame) noexcept;

    } // extern "C"

} // namespace inf_esc_core::loop::inner::api
