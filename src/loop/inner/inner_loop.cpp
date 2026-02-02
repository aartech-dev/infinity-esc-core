/*
* @file inner_loop.cpp
 * @brief Minimal inner-loop motor tick implementation.
 *
 * Responsibilities:
 * - Own deterministic tick sequencing (scheme -> apply_actuation).
 * - Avoid HAL/register access (delegated to board/MCU ABI).
 *
 * [placeholder-version: inner_loop.cpp v3]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_inner_loop.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_apply_actuation.hpp>

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>

#ifndef INF_ESC_ENABLE_INNER_DIAG_LAST_FRAME
#define INF_ESC_ENABLE_INNER_DIAG_LAST_FRAME 0
#endif

namespace {

    namespace inner_api = inf_esc_core::loop::inner::api;
    namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

#if INF_ESC_ENABLE_INNER_DIAG_LAST_FRAME
    static motor_api::ActuationFrame g_last_frame{};
#endif

} // namespace

extern "C" {

void inf_esc_core_inner_init() noexcept {
    motor_api::inf_esc_core_motor_scheme_init();

#if INF_ESC_ENABLE_INNER_DIAG_LAST_FRAME
    g_last_frame = motor_api::ActuationFrame{};
#endif
}

void inf_esc_core_inner_tick_motor(
    const motor_api::InputSnapshot* in,
    const motor_api::SensorsSnapshot* s,
    const motor_api::ControlSnapshot* c,
    motor_api::ActuationFrame* out_frame) noexcept {

    motor_api::ActuationFrame frame{};

    motor_api::inf_esc_core_motor_scheme_step(in, s, c, &frame);

    // Apply to hardware via board/MCU ABI first to minimize actuation latency.
    inner_api::inf_esc_board_apply_actuation(&frame);

#if INF_ESC_ENABLE_INNER_DIAG_LAST_FRAME
    // Keep last frame available for diagnostics if enabled.
    g_last_frame = frame;
#endif

    if (out_frame) {
        *out_frame = frame;
    }
}

} // extern "C"
