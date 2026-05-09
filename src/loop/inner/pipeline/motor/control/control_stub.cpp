/*
 * @file control_stub.cpp
 * @brief Core fallback stub for the external motor control extension ABI.
 *
 * This symbol keeps Core linkable when no external control hook is loaded.
 * Behaviour stays conservative:
 * - drive follows input directly
 * - torque limit stays full scale
 * - brake stays disabled
 * - motor run is not blocked
 *
 * [placeholder-version: control_stub.cpp v2]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_pipeline_snapshots.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

namespace {
    static constexpr motor_api::u16 kMaxQ15 = 32767u;
} // namespace

extern "C" {

void inf_esc_core_motor_control_update(
    const motor_api::PipelineConfigSnapshot* cfg,
    motor_api::PipelinePersistentState* rt,
    motor_api::PipelineStateSnapshot* state) noexcept {
    (void)cfg;
    if (!state) {
        return;
    }

    state->torque_limit_q15 = kMaxQ15;
    state->brake_strength_q15 = 0u;
    state->control.drive_q15 = state->input.command_q15;
    state->control.flags = 0u;

    if (!rt) {
        return;
    }

    rt->control_extension_schema = 0u;
    for (motor_api::u16 i = 0u; i < motor_api::kControlStateWordCapacity; ++i) {
        rt->control_extension_words[i] = 0u;
    }
}

} // extern "C"
