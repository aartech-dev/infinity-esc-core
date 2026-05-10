/**
 * @file input_host_stub.cpp
 * @brief Bare host fallback for the unified motor input symbols (Core).
 *
 * Selected by CMake when INF_ESC_CORE_INPUT_BACKEND=host_stub (host /
 * test builds with no platform HAL linked). Provides the unified motor
 * input C symbols defined in api_input.hpp by returning deterministic
 * zeros: no throttle, no flags, no ERPM.
 *
 * Hot-path role: this is NOT a no-op test fixture. When linked it runs on
 * the inner-loop tick path the same as any other backend; the constant-0
 * accessors are intentional, branchless and trivially inlined by the
 * compiler. Treat changes here with the same scrutiny as other input TUs.
 *
 * Concurrency: stateless. Safe to call from the inner-loop producer.
 *
 * [placeholder-version: input_host_stub.cpp v4]
 */

#include <inf_esc_core/base/types.hpp>

extern "C" {

void inf_esc_core_motor_input_api_rev_2() noexcept {}

void inf_esc_core_motor_input_init() noexcept {}

inf_esc_core::base::u16 inf_esc_core_motor_input_throttle_q15() noexcept {
    return 0u;
}

inf_esc_core::base::u16 inf_esc_core_motor_input_flags() noexcept {
    return 0u;
}

inf_esc_core::base::u32 inf_esc_core_motor_input_erpm_q16() noexcept {
    return 0u;
}

} // extern "C"
