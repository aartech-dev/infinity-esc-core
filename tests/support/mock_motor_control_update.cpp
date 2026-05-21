/**
 * @file mock_motor_control_update.cpp
 * @brief Implementation of the test-side motor control update mock.
 *
 * [placeholder-version: mock_motor_control_update.cpp v1]
 */

#include <support/mock_motor_control_update.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

namespace {
    inf_esc_core::base::u32 g_calls = 0;
    inf_esc_core::base::u16 g_drive_q15 = 0;
    inf_esc_core::base::u16 g_brake_q15 = 0;
    inf_esc_core::base::u16 g_flags = 0;
    bool g_override = false;
    inf_esc_core::base::u16 g_last_command_q15 = 0;
    inf_esc_core::base::u16 g_last_flags = 0;
}

namespace inf_test::mock_motor_control_update {

    void reset() noexcept {
        g_calls = 0;
        g_drive_q15 = 0;
        g_brake_q15 = 0;
        g_flags = 0;
        g_override = false;
        g_last_command_q15 = 0;
        g_last_flags = 0;
    }

    u32 call_count() noexcept { return g_calls; }
    void set_drive_q15(u16 v) noexcept { g_drive_q15 = v; }
    void set_brake_strength_q15(u16 v) noexcept { g_brake_q15 = v; }
    void set_control_flags(u16 v) noexcept { g_flags = v; }
    void set_override(bool enable) noexcept { g_override = enable; }
    u16 last_command_q15() noexcept { return g_last_command_q15; }
    u16 last_flags() noexcept { return g_last_flags; }

} // namespace inf_test::mock_motor_control_update

extern "C" {

void inf_esc_core_motor_control_update(
    const motor_api::PipelineConfigSnapshot* /*cfg*/,
    motor_api::PipelinePersistentState* /*rt*/,
    motor_api::PipelineStateSnapshot* state) noexcept {

    ++g_calls;
    if (!state) {
        return;
    }

    // Capture what the orchestrator actually forwarded so motor
    // bring-up integration tests can assert end-to-end propagation.
    g_last_command_q15 = state->input.command_q15;
    g_last_flags = state->input.flags;

    if (g_override) {
        state->control.drive_q15 = g_drive_q15;
        state->control.flags = g_flags;
        state->brake_strength_q15 = g_brake_q15;
    } else {
        // Default policy: pass the input command through as drive.
        state->control.drive_q15 = state->input.command_q15;
        state->control.flags = 0;
        state->brake_strength_q15 = 0;
    }
}

} // extern "C"
