#pragma once
/**
 * @file mock_hal_analog_throttle.hpp
 * @brief Test-side mock for the platform analog-throttle input HAL ABI.
 *
 * Companion to mock_hal_pwm. Lets tests push deterministic Q15
 * throttle / flag values into the analog-throttle input backend
 * (input_analog_throttle.cpp) without a real ADC peripheral. Also
 * counts init() invocations so the inner-loop init order can be
 * asserted.
 *
 * [placeholder-version: mock_hal_analog_throttle.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_test::mock_hal_analog_throttle {

    void reset() noexcept;
    void set_throttle_q15(inf_esc_core::base::u16 q15) noexcept;
    void set_flags(inf_esc_core::base::u16 flags) noexcept;
    inf_esc_core::base::u32 init_call_count() noexcept;
    inf_esc_core::base::u32 throttle_read_count() noexcept;

} // namespace inf_test::mock_hal_analog_throttle
