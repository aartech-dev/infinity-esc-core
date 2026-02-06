/*
* @file board_apply_actuation_host_stub.cpp
 * @brief Host stub for inf_esc_core_hal_apply_actuation ABI.
 *
 * This file is compiled only when INFINITY_BUILD_MCU=OFF.
 *
 * [placeholder-version: board_apply_actuation_host_stub.cpp v3]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_apply_actuation.hpp>

extern "C" {

void inf_esc_core_hal_apply_actuation(
    const inf_esc_core::loop::inner::pipeline::motor::api::ActuationFrame* /*frame*/) noexcept {
    // Intentionally empty for host builds.
}

} // extern "C"
