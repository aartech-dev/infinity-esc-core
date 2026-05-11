/**
 * @file motor_trace_sink_null.cpp
 * @brief Bare baseline TU for the motor trace sink (Core).
 *
 * Selected by CMake when no trace sink is wanted (e.g. release builds
 * without telemetry, host tests that do not need trace output). Provides
 * the unified motor trace sink C symbols defined in api_trace.hpp by
 * doing nothing.
 *
 * Hot-path role: this is NOT a no-op test fixture. When linked it runs on
 * the inner-loop tick path the same as any other sink; the empty bodies
 * are intentional, branchless and trivially inlined by the compiler.
 * Treat changes here with the same scrutiny as the other sink TUs.
 *
 * Concurrency: stateless. Safe to call from the inner-loop producer.
 *
 * [placeholder-version: motor_trace_sink_null.cpp v2]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_trace.hpp>

namespace trace_api = inf_esc_core::loop::inner::pipeline::motor::trace::api;

extern "C" {

void inf_esc_core_motor_trace_sink_api_rev_1() noexcept {}

void inf_esc_core_motor_trace_sink_init() noexcept {}

void inf_esc_core_motor_trace_sink_on_sample(
    const trace_api::MotorTraceSample* /*sample*/) noexcept {}

} // extern "C"
