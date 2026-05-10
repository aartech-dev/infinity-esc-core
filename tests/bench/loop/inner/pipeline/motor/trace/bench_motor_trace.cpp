/**
 * @file bench_motor_trace.cpp
 * @brief Microbenchmarks for the motor trace wrapper (Core).
 *
 * Measures per-call latency for the loop-facing wrapper that the inner
 * orchestrator invokes once per tick. The mock sink linked into this
 * binary is a counter-only TU; the trend therefore tracks regressions in
 * the wrapper plumbing itself, not in any specific production sink.
 *
 * [placeholder-version: bench_motor_trace.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_trace.hpp>
#include <support/inf_test_runner.hpp>
#include <support/mock_motor_trace_sink.hpp>

namespace trace_api = inf_esc_core::loop::inner::pipeline::motor::trace::api;

extern "C" {
    void inf_esc_core_motor_trace_init() noexcept;
    void inf_esc_core_motor_trace_on_sample(const trace_api::MotorTraceSample* sample) noexcept;
}

int main() {
    INF_TEST_CASE("bench_motor_trace");

    inf_test::mock_motor_trace_sink::reset();
    inf_esc_core_motor_trace_init();

    trace_api::MotorTraceSample s{};
    s.tick_seq = 0u;
    s.input_command_q15 = 16384u;
    s.duty_q15 = 16384u;

    constexpr unsigned long kIter = 200000ul;
    double per_iter_ns = 0.0;

    INF_BENCH_RUN("motor_trace_on_sample_non_null", kIter, per_iter_ns,
        [&](unsigned long /*i*/) {
            inf_esc_core_motor_trace_on_sample(&s);
        });
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 500);

    INF_BENCH_RUN("motor_trace_on_sample_null", kIter, per_iter_ns,
        [&](unsigned long /*i*/) {
            inf_esc_core_motor_trace_on_sample(nullptr);
        });
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 500);

    INF_TEST_MAIN_RETURN();
}
