/*
 * @file apply_actuation_platform.cpp
 * @brief Default MCU apply-actuation backend TU (Core).
 *
 * The unified Core apply-actuation entry forwards to the legacy board HAL
 * symbol implemented by public board repos.
 *
 * [placeholder-version: apply_actuation_platform.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_apply_actuation.hpp>

namespace inner_api = inf_esc_core::loop::inner::api;

extern "C" {

void inf_esc_core_apply_actuation_api_rev_1() noexcept {}

void inf_esc_core_apply_actuation(
    const inner_api::motor_api::ActuationFrame* frame) noexcept {
    if (!frame) {
        return;
    }

    inner_api::inf_esc_core_hal_apply_actuation(frame);
}

} // extern "C"
