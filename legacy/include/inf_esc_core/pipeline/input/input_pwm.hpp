#pragma once
/*
 * @file input_pwm.hpp
 * @brief HAL-level PWM input backend for Core.
 *
 * Classic servo pulse input (1–2 ms) mapped to normalized throttle.
 *
 * [placeholder-version: input_pwm.hpp v2]
 */

#include <cstdint>

namespace inf_esc_core::pipeline::input::pwm_backend {

/**
 * @brief Initialize PWM input backend.
 */
void init() noexcept;

/**
 * @brief Convert latest servo pulse to normalized throttle.
 *
 * 1.0 ms → 0.0
 * 2.0 ms → 1.0
 * Linear interpolation in between.
 *
 * @return Throttle in [0.0 .. 1.0].
 */
float throttle_normalized() noexcept;

/**
 * @brief Return backend flags (currently unused, always 0).
 */
std::uint32_t flags() noexcept;

} // namespace inf_esc_core::pipeline::input::pwm_backend
