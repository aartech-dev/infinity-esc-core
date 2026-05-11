/**
 * @file mock_apply_actuation.cpp
 * @brief Implementation of the test-side apply_actuation mock.
 *
 * Provides inf_esc_core_apply_actuation, the rev_1 link-pin and the
 * platform-side hal_apply_actuation symbol so motor_pipeline tests can
 * link without a real board target.
 *
 * [placeholder-version: mock_apply_actuation.cpp v1]
 */

#include <support/mock_apply_actuation.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

namespace {
    motor_api::ActuationFrame g_last{};
    inf_esc_core::base::u32 g_calls = 0;
}

namespace inf_test::mock_apply_actuation {

    void reset() noexcept {
        g_last = motor_api::ActuationFrame{};
        g_calls = 0;
    }

    u32 call_count() noexcept {
        return g_calls;
    }

    const ActuationFrame& last_frame() noexcept {
        return g_last;
    }

} // namespace inf_test::mock_apply_actuation

extern "C" {

void inf_esc_core_apply_actuation_api_rev_1() noexcept {}

void inf_esc_core_apply_actuation(const motor_api::ActuationFrame* frame) noexcept {
    ++g_calls;
    if (frame) {
        g_last = *frame;
    }
}

void inf_esc_core_hal_apply_actuation_api_rev_1() noexcept {}

void inf_esc_core_hal_apply_actuation(const motor_api::ActuationFrame* /*frame*/) noexcept {
    // The unified inf_esc_core_apply_actuation above already records the
    // frame for tests; the HAL-side stub is here only so the link surface
    // matches a real board.
}

} // extern "C"
