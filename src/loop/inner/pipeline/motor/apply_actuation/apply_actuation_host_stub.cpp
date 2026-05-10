/**
 * @file apply_actuation_host_stub.cpp
 * @brief Host-stub for the unified Core apply-actuation entry.
 *
 * Bare fallback selected when INFINITY_BUILD_MCU=OFF and no external
 * provider has installed an apply-actuation TU. The host build does not
 * have a real PWM peripheral, so this TU is intentionally a no-op.
 * Tests that need to inspect the applied frame use the test-side
 * mock_apply_actuation support library; the unified ABI symbol it
 * provides overrides this stub at link time.
 *
 * [placeholder-version: apply_actuation_host_stub.cpp v2]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_apply_actuation.hpp>

namespace inner_api = inf_esc_core::loop::inner::api;

extern "C" {

void inf_esc_core_apply_actuation_api_rev_1() noexcept {}

void inf_esc_core_apply_actuation(
    const inner_api::motor_api::ActuationFrame* /*frame*/) noexcept {
    // No-op on host: there is no PWM peripheral to drive.
}

} // extern "C"
