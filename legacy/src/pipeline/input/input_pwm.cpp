/*
* @file input_pwm.cpp
 * @brief HAL-level PWM input backend implementation for Core.
 *
 * Maps standard RC pulse width (1–2 ms) to a normalized throttle.
 *
 * [placeholder-version: input_pwm.cpp v2]
 */

#include <inf_esc_core/pipeline/input/input_pwm.hpp>
#include <inf_esc_core/hal/hal_pwm.hpp>

namespace inf_esc_core::pipeline::input::pwm_backend {

void init() noexcept {
    hal::pwm_input_init();
}

float throttle_normalized() noexcept {
    const std::uint32_t pw_us = hal::pwm_input_last_pulse_us();

    if (pw_us <= 1000U) return 0.0f;
    if (pw_us >= 2000U) return 1.0f;

    return (static_cast<float>(pw_us) - 1000.0f) / 1000.0f;
}

std::uint32_t flags() noexcept {
    return 0U;
}

} // namespace inf_esc_core::pipeline::input::pwm_backend
