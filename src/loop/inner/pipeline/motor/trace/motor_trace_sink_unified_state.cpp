/*
 * @file motor_trace_sink_unified_state.cpp
 * @brief Motor trace sink: publish into Core UnifiedState stream.
 *
 * [placeholder-version: motor_trace_sink_unified_state.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_trace.hpp>
#include <inf_esc_core/loop/outer/watchdog/api_unified_state.hpp>
#include <inf_esc_core/loop/outer/watchdog/api_watchdog.hpp>

namespace trace_api = inf_esc_core::loop::inner::pipeline::motor::trace::api;
namespace unified_state_api = inf_esc_core::loop::outer::watchdog::unified_state::api;
namespace watchdog_api = inf_esc_core::loop::outer::watchdog::api;

extern "C" {

void inf_esc_core_motor_trace_sink_api_rev_1() noexcept {}

void inf_esc_core_motor_trace_sink_init() noexcept {}

void inf_esc_core_motor_trace_sink_on_sample(
    const trace_api::MotorTraceSample* sample) noexcept {
    if (!sample) {
        return;
    }

    const auto record = unified_state_api::make_motor_trace_record(*sample, 0u);
    (void)watchdog_api::publish::publish_record(record);
}

} // extern "C"
