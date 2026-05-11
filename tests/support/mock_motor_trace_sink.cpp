/**
 * @file mock_motor_trace_sink.cpp
 * @brief Test-side recordable sink for the motor trace ABI.
 *
 * See mock_motor_trace_sink.hpp.
 *
 * [placeholder-version: mock_motor_trace_sink.cpp v1]
 */

#include <support/mock_motor_trace_sink.hpp>

namespace trace_api = inf_esc_core::loop::inner::pipeline::motor::trace::api;

namespace {

    inf_esc_core::base::u32 g_rev = 0u;
    inf_esc_core::base::u32 g_init = 0u;
    inf_esc_core::base::u32 g_samples = 0u;
    inf_esc_core::base::u32 g_nulls = 0u;
    trace_api::MotorTraceSample g_last{};

} // namespace

namespace inf_test::mock_motor_trace_sink {

    void reset() noexcept {
        g_rev = 0u;
        g_init = 0u;
        g_samples = 0u;
        g_nulls = 0u;
        g_last = trace_api::MotorTraceSample{};
    }

    inf_esc_core::base::u32 init_count() noexcept { return g_init; }
    inf_esc_core::base::u32 rev_call_count() noexcept { return g_rev; }
    inf_esc_core::base::u32 sample_count() noexcept { return g_samples; }
    inf_esc_core::base::u32 null_sample_count() noexcept { return g_nulls; }

    const trace_api::MotorTraceSample& last_sample() noexcept { return g_last; }

} // namespace inf_test::mock_motor_trace_sink

extern "C" {

void inf_esc_core_motor_trace_sink_api_rev_1() noexcept { ++g_rev; }

void inf_esc_core_motor_trace_sink_init() noexcept { ++g_init; }

void inf_esc_core_motor_trace_sink_on_sample(
    const trace_api::MotorTraceSample* sample) noexcept {
    if (!sample) {
        ++g_nulls;
        return;
    }
    ++g_samples;
    g_last = *sample;
}

} // extern "C"
