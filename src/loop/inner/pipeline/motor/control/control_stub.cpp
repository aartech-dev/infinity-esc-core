/*
 * @file control_stub.cpp
 * @brief Core fallback stubs for Engine-owned motor control extension ABI.
 *
 * These symbols keep Core linkable when no Engine control hook is loaded.
 * Behaviour stays conservative:
 * - torque shaping disabled (limit = full scale)
 * - brake intent disabled
 * - power-off brake disabled
 *
 * [placeholder-version: control_stub.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_pipeline_snapshots.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

namespace {
    static constexpr motor_api::u16 kMaxQ15 = 32767;
} // namespace

extern "C" {

void inf_esc_core_motor_torque_shape_eval(
    const motor_api::PipelineConfigSnapshot* cfg,
    motor_api::PipelinePersistentState* rt,
    motor_api::PipelineStateSnapshot* state) noexcept {
    (void)cfg;
    if (!rt || !state) {
        return;
    }
    state->torque_limit_q15 = kMaxQ15;
    rt->torque_limit_prev_q15 = kMaxQ15;
}

void inf_esc_core_motor_brake_intent_update(
    const motor_api::PipelineConfigSnapshot* cfg,
    motor_api::PipelinePersistentState* rt,
    motor_api::PipelineStateSnapshot* state) noexcept {
    (void)cfg;
    if (!rt || !state) {
        return;
    }
    rt->brake_prev_command_q15 = state->input.command_q15;
    rt->brake_filtered_command_q15 = state->input.command_q15;
    rt->brake_ramp_state_q15 = 0;
    state->brake_strength_q15 = 0;
}

void inf_esc_core_motor_poweroff_brake_eval(
    const motor_api::PipelineConfigSnapshot* cfg,
    motor_api::PipelinePersistentState* rt,
    motor_api::PipelineStateSnapshot* state) noexcept {
    (void)cfg;
    if (!rt || !state) {
        return;
    }
    rt->poweroff_brake_active = 0;
    rt->poweroff_enter_counter = 0;
    rt->poweroff_release_counter = 0;
    rt->poweroff_hold_counter = 0;
}

} // extern "C"
