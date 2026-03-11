/*
 * @file apply_actuation_host_stub.cpp
 * @brief Host stub for the unified Core apply-actuation entry.
 *
 * [placeholder-version: apply_actuation_host_stub.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_apply_actuation.hpp>

namespace inner_api = inf_esc_core::loop::inner::api;

extern "C" {

void inf_esc_core_apply_actuation_api_rev_1() noexcept {}

void inf_esc_core_apply_actuation(
    const inner_api::motor_api::ActuationFrame* /*frame*/) noexcept {
    // Intentionally empty for host builds.
}

} // extern "C"
