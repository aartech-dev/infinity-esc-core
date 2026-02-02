#pragma once
/*
 * include/inf_esc_core/hal/hal_pwm.hpp
 * [placeholder-version: hal_pwm.hpp v1]
 *
 * Minimal HAL-facing PWM input interface (servo pulse capture).
 * - No vendor headers here.
 * - Implementations live under src/hal/ (per MCU family).
 */

#include <cstdint>

namespace inf_esc_core::hal {

// Initialize timer/input-capture for PWM input.
void pwm_input_init() noexcept;

// Return the latest pulse width in microseconds (e.g., 1000..2000).
// Returns 0 if no valid pulse captured yet.
uint32_t pwm_input_last_pulse_us() noexcept;

} // namespace inf_esc_core::hal
