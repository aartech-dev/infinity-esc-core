/*
 * @file motor_trace_sink_local.cpp
 * @brief Motor trace sink: local storage wrapper (Core).
 *
 * [placeholder-version: motor_trace_sink_local.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_trace.hpp>

namespace trace_api = inf_esc_core::loop::inner::pipeline::motor::trace::api;

extern "C" {

// Platform ABI for storage (implemented by board/MCU repo).
void inf_esc_core_hal_motor_trace_api_rev_1() noexcept;
void inf_esc_core_hal_motor_trace_init() noexcept;
void inf_esc_core_hal_motor_trace_store_sample(
    const trace_api::MotorTraceSample* sample) noexcept;

void inf_esc_core_motor_trace_sink_api_rev_1() noexcept {}

void inf_esc_core_motor_trace_sink_init() noexcept {
    void (*volatile rev)() noexcept = &inf_esc_core_hal_motor_trace_api_rev_1;
    (void)rev;
    inf_esc_core_hal_motor_trace_init();
}

void inf_esc_core_motor_trace_sink_on_sample(
    const trace_api::MotorTraceSample* sample) noexcept {
    if (!sample) {
        return;
    }
    inf_esc_core_hal_motor_trace_store_sample(sample);
}

} // extern "C"
