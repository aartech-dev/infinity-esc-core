/*
 * @file motor_trace_sink_null.cpp
 * @brief Motor trace sink: /dev/null (Core).
 *
 * [placeholder-version: motor_trace_sink_null.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_trace.hpp>

namespace trace_api = inf_esc_core::loop::inner::pipeline::motor::trace::api;

extern "C" {

void inf_esc_core_motor_trace_sink_api_rev_1() noexcept {}

void inf_esc_core_motor_trace_sink_init() noexcept {}

void inf_esc_core_motor_trace_sink_on_sample(
    const trace_api::MotorTraceSample* /*sample*/) noexcept {}

} // extern "C"
