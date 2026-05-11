#pragma once
/**
 * @file mock_hal_pwm.hpp
 * @brief Test-side mock for the platform PWM input HAL ABI.
 *
 * Allows tests to push deterministic throttle / flag values into the PWM
 * input backend without a real MCU peripheral.
 *
 * [placeholder-version: mock_hal_pwm.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_test::mock_hal_pwm {

    void reset() noexcept;
    void set_throttle_q15(inf_esc_core::base::u16 q15) noexcept;
    void set_flags(inf_esc_core::base::u16 flags) noexcept;
    inf_esc_core::base::u32 init_call_count() noexcept;

} // namespace inf_test::mock_hal_pwm
