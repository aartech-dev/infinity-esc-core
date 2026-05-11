/**
 * @file mock_hal_pwm.cpp
 * @brief Implementation of the test-side platform PWM HAL mock.
 *
 * Provides controllable values for the PWM input backend's HAL surface and
 * pins the rev_1 symbol so the production rev gate resolves at link time.
 *
 * [placeholder-version: mock_hal_pwm.cpp v1]
 */

#include <support/mock_hal_pwm.hpp>

namespace {
    inf_esc_core::base::u16 g_throttle_q15 = 0;
    inf_esc_core::base::u16 g_flags = 0;
    inf_esc_core::base::u32 g_init_calls = 0;
}

namespace inf_test::mock_hal_pwm {

    void reset() noexcept {
        g_throttle_q15 = 0;
        g_flags = 0;
        g_init_calls = 0;
    }

    void set_throttle_q15(inf_esc_core::base::u16 q15) noexcept {
        g_throttle_q15 = q15;
    }

    void set_flags(inf_esc_core::base::u16 flags) noexcept {
        g_flags = flags;
    }

    inf_esc_core::base::u32 init_call_count() noexcept {
        return g_init_calls;
    }

} // namespace inf_test::mock_hal_pwm

extern "C" {

void inf_esc_core_hal_pwm_api_rev_1() noexcept {}

void inf_esc_core_hal_pwm_init() noexcept {
    ++g_init_calls;
}

inf_esc_core::base::u16 inf_esc_core_hal_pwm_throttle_q15() noexcept {
    return g_throttle_q15;
}

inf_esc_core::base::u16 inf_esc_core_hal_pwm_flags() noexcept {
    return g_flags;
}

} // extern "C"
