/*
* @file input_pwm.cpp
 * @brief PWM input backend TU for Core (unified motor input contract).
 *
 * This TU provides the unified motor input C symbols:
 * - inf_esc_core_motor_input_api_rev_2()
 * - inf_esc_core_motor_input_init()
 * - inf_esc_core_motor_input_throttle_q15()
 * - inf_esc_core_motor_input_flags()
 * - inf_esc_core_motor_input_erpm_q16()
 *
 * It delegates implementation to the platform ABI:
 * - inf_esc_core_hal_pwm_init()
 * - inf_esc_core_hal_pwm_throttle_q15()
 * - inf_esc_core_hal_pwm_flags()
 *
 * [placeholder-version: input_pwm.cpp v6]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/input/input_pwm.hpp>

extern "C" {

void inf_esc_core_motor_input_api_rev_2() noexcept {
}

void inf_esc_core_motor_input_init() noexcept {
    inf_esc_core::loop::inner::pipeline::motor::input::detail::inf_esc_core_hal_pwm_init();
}

inf_esc_core::base::u16 inf_esc_core_motor_input_throttle_q15() noexcept {
    return inf_esc_core::loop::inner::pipeline::motor::input::detail::inf_esc_core_hal_pwm_throttle_q15();
}

inf_esc_core::base::u16 inf_esc_core_motor_input_flags() noexcept {
    return inf_esc_core::loop::inner::pipeline::motor::input::detail::inf_esc_core_hal_pwm_flags();
}

inf_esc_core::base::u32 inf_esc_core_motor_input_erpm_q16() noexcept {
    return static_cast<inf_esc_core::base::u32>(0U);
}

} // extern "C"
