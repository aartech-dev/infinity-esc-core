/**
 * @file motor_trace_sink_unified_state.cpp
 * @brief Motor trace sink TU: publish into the Core UnifiedState stream.
 *
 * Provides the unified motor trace sink C symbols defined in api_trace.hpp
 * by packaging each sample into a UnifiedState record and publishing it
 * onto the outer-loop ring. Stateless apart from the publisher's own ring
 * state.
 *
 * Concurrency: single producer (inner loop). publish_record is documented
 * as wait-free for the single-producer case used here.
 *
 * Hot path: each on_sample() is one record build + one ring push. Both
 * the make_motor_trace_record helper and publish_record are noexcept and
 * inlinable on LTO builds.
 *
 * [placeholder-version: motor_trace_sink_unified_state.cpp v2]
 */

#include <inf_esc_core/init_registry/api_init_registry.hpp>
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

    // Record sequence number argument is 0 here because the UnifiedState
    // ring assigns its own monotonic seq on publish; the trace tick_seq
    // already lives inside the sample payload.
    const auto record = unified_state_api::make_motor_trace_record(*sample, 0u);

    // Publish into the outer-loop ring. The return value indicates whether
    // a slot was reserved; on a saturated ring the publisher drops the
    // sample on purpose to keep the inner loop wait-free. Trace is best-
    // effort, so the discard is acceptable and intentionally not surfaced
    // as an error here.
    (void)watchdog_api::publish::publish_record(record);
}

} // extern "C"

namespace {
::inf_esc_core::init_registry::InitStatus motor_trace_sink_init_v2() noexcept {
    inf_esc_core_motor_trace_sink_init();
    return ::inf_esc_core::init_registry::InitStatus::kOk;
}
}  // namespace

INF_ESC_REGISTER_INIT_V2_PRIO(
    motor_trace_sink_unified_state_core,
    &motor_trace_sink_init_v2,
    nullptr,
    ::inf_esc_core::init_registry::EntryKind::kCoreInit,
    /* capability_atom_id */ 0x5003u,
    /* exec_priority      */ 35u);
