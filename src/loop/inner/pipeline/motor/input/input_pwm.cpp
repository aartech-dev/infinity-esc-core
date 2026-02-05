/*
* @file input_pwm.cpp
 * @brief PWM input backend TU for Core (unified motor input contract).
 *
 * This TU provides the unified motor input C symbols:
 * - inf_esc_core_motor_input_init()
 * - inf_esc_core_motor_input_throttle_q15()
 * - inf_esc_core_motor_input_flags()
 *
 * It delegates implementation to the platform ABI:
 * - inf_esc_platform_pwm_init()
 * - inf_esc_platform_pwm_throttle_q15()
 * - inf_esc_platform_pwm_flags()
 *
 * [placeholder-version: input_pwm.cpp v4]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/input/input_pwm.hpp>

extern "C" {

void inf_esc_core_motor_input_init() noexcept {
    inf_esc_core::loop::inner::pipeline::motor::input::detail::inf_esc_platform_pwm_init();
}

inf_esc_core::base::u16 inf_esc_core_motor_input_throttle_q15() noexcept {
    return inf_esc_core::loop::inner::pipeline::motor::input::detail::inf_esc_platform_pwm_throttle_q15();
}

inf_esc_core::base::u16 inf_esc_core_motor_input_flags() noexcept {
    return static_cast<inf_esc_core::base::u16>(
        inf_esc_core::loop::inner::pipeline::motor::input::detail::inf_esc_platform_pwm_flags());
}

} // extern "C"
