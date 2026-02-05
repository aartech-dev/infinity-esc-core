/*
* @file pipeline_config_manager.cpp
 * @brief Double-buffer config publish for shared Inner pipeline config (RCU-style).
 *
 * Design:
 * - Two static buffers.
 * - One atomic pointer (acquire/release) to the active buffer.
 * - Single producer requirement: publish must be serialized on the producer side.
 *
 * No dynamic allocation, no locks. Uses compiler atomics when available and std::atomic otherwise.
 *
 * NOTE:
 * - Symbol names are currently motor-oriented to match existing ABI decisions:
 *   inf_esc_core_motor_pipeline_config_publish / inf_esc_core_motor_pipeline_config_acquire
 * - a Payload type is the shared PipelineConfigSnapshot for all Inner pipelines.
 *
 * [placeholder-version: pipeline_config_manager.cpp v5]
 */

#include <inf_esc_core/loop/inner/pipeline/api/api_pipeline_config.hpp>

// Compiler atomics is preferred. Use std::atomic only when required by the toolchain.
#if defined(__GNUC__) || defined(__clang__)
#define INF_ESC_CORE_HAS_GNU_ATOMICS 1
#else
#define INF_ESC_CORE_HAS_GNU_ATOMICS 0
#endif

#if !INF_ESC_CORE_HAS_GNU_ATOMICS
#include <atomic>
#endif

namespace cfg_api = inf_esc_core::loop::inner::pipeline::api;

namespace {
    static cfg_api::PipelineConfigSnapshot g_cfg_buffers[2]{};

#if INF_ESC_CORE_HAS_GNU_ATOMICS
    static cfg_api::PipelineConfigSnapshot* g_active = &g_cfg_buffers[0];

    static inline cfg_api::PipelineConfigSnapshot* active_ptr() noexcept {
        return __atomic_load_n(&g_active, __ATOMIC_ACQUIRE);
    }

    static inline void store_active(cfg_api::PipelineConfigSnapshot* ptr) noexcept {
        __atomic_store_n(&g_active, ptr, __ATOMIC_RELEASE);
    }
#else
    static std::atomic<cfg_api::PipelineConfigSnapshot*> g_active{&g_cfg_buffers[0]};

    static inline cfg_api::PipelineConfigSnapshot* active_ptr() noexcept {
        return g_active.load(std::memory_order_acquire);
    }

    static inline void store_active(cfg_api::PipelineConfigSnapshot* ptr) noexcept {
        g_active.store(ptr, std::memory_order_release);
    }
#endif

    static inline cfg_api::PipelineConfigSnapshot* select_back_buffer() noexcept {
        cfg_api::PipelineConfigSnapshot* active = active_ptr();
        return (active == &g_cfg_buffers[0]) ? &g_cfg_buffers[1] : &g_cfg_buffers[0];
    }
} // namespace

extern "C" {

void inf_esc_core_motor_pipeline_config_publish(
    const inf_esc_core::loop::inner::pipeline::api::PipelineConfigSnapshot* cfg) noexcept {

    if (!cfg) {
        return;
    }

    cfg_api::PipelineConfigSnapshot* back = select_back_buffer();

    // Copy new config into back buffer.
    *back = *cfg;

    // Publish pointer with release semantics.
    store_active(back);
}

const inf_esc_core::loop::inner::pipeline::api::PipelineConfigSnapshot*
inf_esc_core_motor_pipeline_config_acquire() noexcept {

    // Acquire semantics so all fields in the published buffer are visible.
    return active_ptr();
}

} // extern "C"
