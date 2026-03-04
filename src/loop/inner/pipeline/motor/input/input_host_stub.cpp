/*
* @file input_host_stub.cpp
 * @brief Host stub motor input backend TU (Core).
 *
 * This TU is intended for host builds where no platform ABI is linked.
 * It provides the unified motor input C symbols consumed by api_input.hpp.
 *
* [placeholder-version: input_host_stub.cpp v3]
 */

#include <inf_esc_core/base/types.hpp>

extern "C" {

void inf_esc_core_motor_input_api_rev_2() noexcept {}

void inf_esc_core_motor_input_init() noexcept {
}

inf_esc_core::base::u16 inf_esc_core_motor_input_throttle_q15() noexcept {
    return static_cast<inf_esc_core::base::u16>(0U);
}

inf_esc_core::base::u16 inf_esc_core_motor_input_flags() noexcept {
    return static_cast<inf_esc_core::base::u16>(0U);
}

inf_esc_core::base::u32 inf_esc_core_motor_input_erpm_q16() noexcept {
    return static_cast<inf_esc_core::base::u32>(0U);
}

} // extern "C"
