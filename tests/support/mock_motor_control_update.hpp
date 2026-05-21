#pragma once
/**
 * @file mock_motor_control_update.hpp
 * @brief Test-side mock for the externally-supplied motor control
 *        extension hook.
 *
 * The motor_pipeline orchestrator calls inf_esc_core_motor_control_update
 * mid-tick to let the external control extension populate
 * state->control / state->torque_limit_q15 / state->brake_strength_q15
 * etc. Production builds resolve this symbol from an external repo; for
 * host tests we substitute a controllable mock.
 *
 * Tests can install a "policy" that mirrors specific input fields into
 * state.control before motor_pipeline reads it. The default policy
 * passes input.command_q15 straight into state.control.drive_q15 (the
 * minimum any sane control extension would do).
 *
 * [placeholder-version: mock_motor_control_update.hpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_pipeline_snapshots.hpp>

namespace inf_test::mock_motor_control_update {

    using inf_esc_core::loop::inner::pipeline::motor::api::PipelineConfigSnapshot;
    using inf_esc_core::loop::inner::pipeline::motor::api::PipelinePersistentState;
    using inf_esc_core::loop::inner::pipeline::motor::api::PipelineStateSnapshot;
    using inf_esc_core::base::u32;
    using inf_esc_core::base::u16;

    void reset() noexcept;
    u32 call_count() noexcept;

    // Override the per-tick output so tests can drive specific control
    // states without rewiring the whole input chain.
    void set_drive_q15(u16 drive_q15) noexcept;
    void set_brake_strength_q15(u16 brake_strength_q15) noexcept;
    void set_control_flags(u16 flags) noexcept;
    // When ON, the mock writes the configured drive / brake / flag values
    // into state.control regardless of input. When OFF (default), it
    // mirrors input.command_q15 into state.control.drive_q15.
    void set_override(bool enable) noexcept;

    // Captured copies of the most recently observed input fields. Lets
    // motor bring-up integration tests assert what the orchestrator
    // actually forwarded into the control stage without instrumenting
    // motor_pipeline.cpp itself. Reset by reset().
    u16 last_command_q15() noexcept;
    u16 last_flags() noexcept;

} // namespace inf_test::mock_motor_control_update
