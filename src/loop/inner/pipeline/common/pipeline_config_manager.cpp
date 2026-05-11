/**
 * @file pipeline_config_manager.cpp
 * @brief Double-buffered config publish for the shared Inner pipeline
 *        rulebook (RCU-style).
 *
 * Implements the unified C symbols declared in api_pipeline_config.hpp:
 *  - inf_esc_core_inner_pipeline_config_publish
 *  - inf_esc_core_inner_pipeline_config_acquire
 *
 * Design:
 *  - Two static buffers backing the published PipelineConfigSnapshot.
 *  - One atomic pointer (acquire / release) selects the active buffer.
 *  - Single producer requirement: publish() must be serialized on the
 *    producer side; consumers may acquire concurrently.
 *  - No dynamic allocation, no locks.
 *
 * Concurrency:
 *  - Producer (Outer): release-store on the published pointer after the
 *    new buffer is fully written.
 *  - Consumer (Inner): acquire-load on the published pointer; all fields
 *    in the buffer pointed to are guaranteed visible.
 *
 * Hot path: acquire() runs once per inner-loop tick; it is a single
 * atomic load with no allocation. publish() runs at the much slower
 * Outer rate and carries the back-buffer copy.
 *
 * Toolchain: requires GCC/Clang __atomic_* builtins. Other toolchains
 * must supply their own backend TU (the Core no-stdlib policy forbids
 * pulling in `<atomic>` as a fallback).
 *
 * [placeholder-version: pipeline_config_manager.cpp v6]
 */

#include <inf_esc_core/loop/inner/pipeline/api/api_pipeline_config.hpp>

#if !defined(__GNUC__) && !defined(__clang__)
#error "pipeline_config_manager.cpp requires GCC or Clang __atomic_* builtins; no <atomic> fallback is allowed in Core."
#endif

namespace cfg_api = inf_esc_core::loop::inner::pipeline::api;

namespace {

    static cfg_api::PipelineConfigSnapshot g_cfg_buffers[2]{};
    static cfg_api::PipelineConfigSnapshot* g_active = &g_cfg_buffers[0];

    static inline cfg_api::PipelineConfigSnapshot* active_ptr() noexcept {
        return __atomic_load_n(&g_active, __ATOMIC_ACQUIRE);
    }

    static inline void store_active(cfg_api::PipelineConfigSnapshot* ptr) noexcept {
        __atomic_store_n(&g_active, ptr, __ATOMIC_RELEASE);
    }

    static inline cfg_api::PipelineConfigSnapshot* select_back_buffer() noexcept {
        // Single-producer invariant: publish() callers do not race with
        // each other, so reading the active pointer with acquire and
        // picking the other buffer is race-free against writers.
        cfg_api::PipelineConfigSnapshot* active = active_ptr();
        return (active == &g_cfg_buffers[0]) ? &g_cfg_buffers[1] : &g_cfg_buffers[0];
    }

} // namespace

extern "C" {

void inf_esc_core_inner_pipeline_config_publish(
    const cfg_api::PipelineConfigSnapshot* cfg) noexcept {
    if (!cfg) {
        return;
    }

    cfg_api::PipelineConfigSnapshot* back = select_back_buffer();

    // Copy new config into back buffer.
    *back = *cfg;

    // Publish pointer with release semantics so consumers acquiring after
    // this point observe every byte of the new buffer.
    store_active(back);
}

const cfg_api::PipelineConfigSnapshot*
inf_esc_core_inner_pipeline_config_acquire() noexcept {
    // Acquire load pairs with the release store in publish() so all
    // fields in the published buffer are visible to the caller.
    return active_ptr();
}

} // extern "C"
