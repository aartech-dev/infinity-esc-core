/**
 * @file mock_motor_scheme_step.cpp
 * @brief Implementation of the test-side motor scheme step mock.
 *
 * Linked into every test executable via the inf_esc_core_test_support
 * object library. Provides controllable, instrumented stand-ins for
 * inf_esc_core_motor_scheme_step and _init so tests do not need to bring
 * in a real commutation backend TU.
 *
 * [placeholder-version: mock_motor_scheme_step.cpp v1]
 */

#include <support/mock_motor_scheme_step.hpp>

namespace {
    inf_esc_core::base::u32 g_step_call_count = 0;
    inf_esc_core::base::u8 g_last_sector = 0xFFu;
}

namespace inf_test::mock_scheme {

    void reset() noexcept {
        g_step_call_count = 0;
        g_last_sector = 0xFFu;
    }

    u32 step_call_count() noexcept {
        return g_step_call_count;
    }

    u8 last_sector() noexcept {
        return g_last_sector;
    }

} // namespace inf_test::mock_scheme

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

extern "C" {

void inf_esc_core_motor_scheme_api_rev_1() noexcept {}

void inf_esc_core_motor_scheme_init() noexcept {}

void inf_esc_core_motor_scheme_step(
    const motor_api::InputSnapshot* /*in*/,
    const motor_api::SensorsSnapshot* s,
    const motor_api::ControlSnapshot* /*c*/,
    motor_api::ActuationFrame* out_frame) noexcept {

    ++g_step_call_count;
    if (s) {
        g_last_sector = s->sector_0_5;
    }
    if (out_frame) {
        // Produce a recognisable but non-trivial frame so tests can see
        // that the mock ran (vs. align-skip-mock-call optimisation).
        *out_frame = motor_api::ActuationFrame{};
        out_frame->mode = motor_api::ActuationMode::drive;
        out_frame->duty_q15 = 0x1000u;
        out_frame->flags = 0u;
    }
}

} // extern "C"
