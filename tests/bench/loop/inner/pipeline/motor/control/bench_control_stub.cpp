/**
 * @file bench_control_stub.cpp
 * @brief Microbenchmarks for the Core motor control stub baseline.
 *
 * Two scenarios:
 *   - steady-state (extension schema already 0; clear_extension is a noop)
 *   - transition (extension schema non-zero on every tick; clear runs)
 *
 * BENCH lines are CSV-parseable for trend tracking.
 *
 * [placeholder-version: bench_control_stub.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_pipeline_snapshots.hpp>
#include <support/inf_test_runner.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;
namespace cfg_api = inf_esc_core::loop::inner::pipeline::api;

extern "C" void inf_esc_core_motor_control_update(
    const motor_api::PipelineConfigSnapshot*,
    motor_api::PipelinePersistentState*,
    motor_api::PipelineStateSnapshot*) noexcept;

int main() {
    INF_TEST_CASE("bench_control_stub");

    constexpr unsigned long kIter = 200000ul;
    double per_iter_ns = 0.0;

    motor_api::PipelineStateSnapshot st{};
    st.input.command_q15 = 12345u;

    motor_api::PipelinePersistentState rt_steady{};
    INF_BENCH_RUN("control_stub_steady", kIter, per_iter_ns,
        [&](unsigned long /*i*/) {
            inf_esc_core_motor_control_update(nullptr, &rt_steady, &st);
        });
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 500);

    motor_api::PipelinePersistentState rt_transition{};
    INF_BENCH_RUN("control_stub_transition", kIter, per_iter_ns,
        [&](unsigned long /*i*/) {
            // Force the transition path on every iteration: stamp a
            // non-zero schema so clear_extension actually wipes.
            rt_transition.control_extension_schema = 0x1u;
            inf_esc_core_motor_control_update(nullptr, &rt_transition, &st);
        });
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 2000);

    INF_TEST_MAIN_RETURN();
}
