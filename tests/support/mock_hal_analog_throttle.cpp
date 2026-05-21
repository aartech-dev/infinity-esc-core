/**
 * @file mock_hal_analog_throttle.cpp
 * @brief Implementation of the test-side platform analog-throttle HAL mock.
 *
 * Provides controllable Q15 / flag values for the analog-throttle input
 * backend's HAL surface and pins the rev_1 symbol so the production
 * rev gate resolves at link time. Adds a throttle-read counter that
 * lets motor bring-up integration tests assert the inner loop is
 * actually pulling the sample each tick (the failure mode the 2026-05-21
 * audit caught: a backend that never published, so the throttle latch
 * stayed at 0 forever).
 *
 * [placeholder-version: mock_hal_analog_throttle.cpp v1]
 */

#include <support/mock_hal_analog_throttle.hpp>

namespace {
    inf_esc_core::base::u16 g_throttle_q15 = 0;
    inf_esc_core::base::u16 g_flags = 0;
    inf_esc_core::base::u32 g_init_calls = 0;
    inf_esc_core::base::u32 g_throttle_reads = 0;
}

namespace inf_test::mock_hal_analog_throttle {

    void reset() noexcept {
        g_throttle_q15 = 0;
        g_flags = 0;
        g_init_calls = 0;
        g_throttle_reads = 0;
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

    inf_esc_core::base::u32 throttle_read_count() noexcept {
        return g_throttle_reads;
    }

} // namespace inf_test::mock_hal_analog_throttle

extern "C" {

void inf_esc_core_hal_analog_throttle_api_rev_1() noexcept {}

void inf_esc_core_hal_analog_throttle_init() noexcept {
    ++g_init_calls;
}

inf_esc_core::base::u16 inf_esc_core_hal_analog_throttle_q15() noexcept {
    ++g_throttle_reads;
    return g_throttle_q15;
}

inf_esc_core::base::u16 inf_esc_core_hal_analog_throttle_flags() noexcept {
    return g_flags;
}

} // extern "C"
