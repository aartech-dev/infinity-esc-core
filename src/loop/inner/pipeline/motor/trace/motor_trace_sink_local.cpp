/**
 * @file motor_trace_sink_local.cpp
 * @brief Motor trace sink TU: local platform storage backend (Core).
 *
 * Provides the unified motor trace sink C symbols defined in api_trace.hpp
 * by delegating to the platform local-storage HAL declared in
 * motor_trace_hal.hpp. The platform layer owns ring-buffer / DMA / flash
 * state; this TU is stateless.
 *
 * Concurrency: single producer (inner loop). The unified accessors are
 * called once per tick by motor_trace.cpp.
 *
 * Hot path: on_sample is a single direct call into the HAL. The compiler
 * typically inlines the HAL stub on LTO builds.
 *
 * [placeholder-version: motor_trace_sink_local.cpp v2]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_trace.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/trace/motor_trace_hal.hpp>

namespace trace_api = inf_esc_core::loop::inner::pipeline::motor::trace::api;
namespace trace_hal = inf_esc_core::loop::inner::pipeline::motor::trace::detail;

extern "C" {

void inf_esc_core_motor_trace_sink_api_rev_1() noexcept {}

void inf_esc_core_motor_trace_sink_init() noexcept {
    // Linker-pinned revision gate for the platform trace HAL: invoking the
    // noexcept rev_1 symbol forces it to be required at link time even
    // with aggressive LTO/DCE. A missing or mismatched HAL fails to link
    // instead of producing UB at runtime. Direct call replaces the older
    // volatile-pointer trick.
    trace_hal::inf_esc_core_hal_motor_trace_api_rev_1();

    trace_hal::inf_esc_core_hal_motor_trace_init();
}

void inf_esc_core_motor_trace_sink_on_sample(
    const trace_api::MotorTraceSample* sample) noexcept {
    if (!sample) {
        return;
    }
    trace_hal::inf_esc_core_hal_motor_trace_store_sample(sample);
}

} // extern "C"
