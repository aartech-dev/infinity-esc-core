/*
* @file pipeline_config_manager.cpp
 * @brief Double-buffer config publish for motor pipeline (RCU-style).
 *
 * Design:
 * - Two static buffers.
 * - One atomic pointer (acquire/release) to the active buffer.
 * - Single producer requirement: publish must be serialized on producer side.
 *
 * No dynamic allocation, no locks, no std::atomic dependency.
 *
 * [placeholder-version: pipeline_config_manager.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_pipeline_snapshots.hpp>

namespace {
    using motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

    static motor_api::PipelineConfigSnapshot g_cfg_buffers[2]{};
    static motor_api::PipelineConfigSnapshot* g_active = &g_cfg_buffers[0];

    static inline motor_api::PipelineConfigSnapshot* select_back_buffer() noexcept {
        return (g_active == &g_cfg_buffers[0]) ? &g_cfg_buffers[1] : &g_cfg_buffers[0];
    }
}

extern "C" {

void inf_esc_core_motor_pipeline_config_publish(
    const motor_api::PipelineConfigSnapshot* cfg) noexcept {

    if (!cfg) {
        return;
    }

    motor_api::PipelineConfigSnapshot* back = select_back_buffer();

    // Copy new config into back buffer.
    *back = *cfg;

    // Publish pointer with release semantics.
    __atomic_store_n(&g_active, back, __ATOMIC_RELEASE);
}

const motor_api::PipelineConfigSnapshot* inf_esc_core_motor_pipeline_config_acquire() noexcept {
    // Acquire semantics so all fields in the published buffer are visible.
    return __atomic_load_n(&g_active, __ATOMIC_ACQUIRE);
}

} // extern "C"
