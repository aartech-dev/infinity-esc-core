/*
 * @file motor_trace.cpp
 * @brief Motor determinism trace loop wrapper (Core).
 *
 * [placeholder-version: motor_trace.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_trace.hpp>

namespace trace_api = inf_esc_core::loop::inner::pipeline::motor::trace::api;

extern "C" {

void inf_esc_core_motor_trace_init() noexcept {
    void (*volatile rev)() noexcept = &trace_api::detail::inf_esc_core_motor_trace_sink_api_rev_1;
    (void)rev;
    trace_api::detail::inf_esc_core_motor_trace_sink_init();
}

void inf_esc_core_motor_trace_on_sample(
    const trace_api::MotorTraceSample* sample) noexcept {
    if (!sample) {
        return;
    }
    trace_api::detail::inf_esc_core_motor_trace_sink_on_sample(sample);
}

} // extern "C"
