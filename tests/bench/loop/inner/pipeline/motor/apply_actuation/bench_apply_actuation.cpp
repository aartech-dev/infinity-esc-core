/**
 * @file bench_apply_actuation.cpp
 * @brief Microbenchmarks for the unified Core apply-actuation entry.
 *
 * Measures per-call latency for the inline wrapper plus the unified TU
 * (host_stub or platform). On host the platform TU is not built, so this
 * is a host_stub measurement; the trend is still informative for
 * regressions in the wrapper / unified-entry plumbing.
 *
 * [placeholder-version: bench_apply_actuation.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_apply_actuation.hpp>
#include <support/inf_test_runner.hpp>

namespace inner_api = inf_esc_core::loop::inner::api;
namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

int main() {
    INF_TEST_CASE("bench_apply_actuation");

    motor_api::ActuationFrame f{};
    f.mode = motor_api::ActuationMode::drive;
    f.duty_q15 = 16384u;

    constexpr unsigned long kIter = 200000ul;
    double per_iter_ns = 0.0;

    INF_BENCH_RUN("apply_actuation_inline_wrapper", kIter, per_iter_ns,
        [&](unsigned long /*i*/) {
            inner_api::apply_actuation(&f);
        });
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 500);

    INF_BENCH_RUN("apply_actuation_direct_unified", kIter, per_iter_ns,
        [&](unsigned long /*i*/) {
            inner_api::detail::inf_esc_core_apply_actuation(&f);
        });
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 500);

    INF_TEST_MAIN_RETURN();
}
