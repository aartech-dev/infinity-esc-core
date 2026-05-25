/**
 * @file motor_trace.cpp
 * @brief Motor determinism trace loop wrapper TU (Core).
 *
 * Provides the loop-facing `inf_esc_core_motor_trace_*` symbols defined
 * in api_trace.hpp. Each call is a thin forward to the selected sink TU
 * (local / null / unified_state / external override).
 *
 * Concurrency: single producer (inner loop). Stateless wrapper; any state
 * lives in the sink TU.
 *
 * Hot path: on_sample() runs once per tick. The null check + indirect
 * sink call is one branch and one direct call; the compiler typically
 * inlines the sink stub on LTO builds.
 *
 * [placeholder-version: motor_trace.cpp v2]
 */

#include <inf_esc_core/init_registry/api_init_registry.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_trace.hpp>

namespace trace_api = inf_esc_core::loop::inner::pipeline::motor::trace::api;

extern "C" {

void inf_esc_core_motor_trace_init() noexcept {
    // Linker-pinned revision gate for the sink ABI: invoking the noexcept
    // rev_1 symbol forces the sink TU to provide it at link time even with
    // aggressive LTO/DCE. A missing or mismatched sink fails to link
    // instead of producing UB at runtime. Direct call replaces the older
    // volatile-pointer trick.
    trace_api::detail::inf_esc_core_motor_trace_sink_api_rev_1();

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

// v2.1.0 Phase 3.B-tail: motor_trace_init migrated into init_list_v2.
namespace {
::inf_esc_core::init_registry::InitStatus motor_trace_init_v2() noexcept {
    inf_esc_core_motor_trace_init();
    return ::inf_esc_core::init_registry::InitStatus::kOk;
}
}  // namespace

INF_ESC_REGISTER_INIT_V2(
    motor_trace_core,
    &motor_trace_init_v2,
    nullptr,
    ::inf_esc_core::init_registry::EntryKind::kCoreInit,
    /* capability_atom_id */ 0x4002u);
