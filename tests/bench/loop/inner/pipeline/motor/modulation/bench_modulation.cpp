/**
 * @file bench_modulation.cpp
 * @brief Microbenchmarks for inf_esc_core_motor_modulation_step (Core).
 *
 * Measures per-iteration latency of the four hot paths:
 *   - floating mode (drive=0, brake=0)
 *   - drive mode    (drive>0, brake=0)
 *   - brake mode    (brake>0)
 *   - alternating   (worst-case branch prediction)
 *
 * BENCH lines are CSV-parseable for trend tracking.
 *
 * [placeholder-version: bench_modulation.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_modulation.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_pipeline_snapshots.hpp>
#include <support/inf_test_runner.hpp>

namespace mod = inf_esc_core::loop::inner::pipeline::motor::api::modulation;
namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

int main() {
    INF_TEST_CASE("bench_modulation");

    constexpr unsigned long kIter = 200000ul;
    double per_iter_ns = 0.0;

    motor_api::ActuationFrame f{};
    motor_api::PipelineStateSnapshot st_floating{};
    motor_api::PipelineStateSnapshot st_drive{};
    st_drive.control.drive_q15 = 16384u;
    motor_api::PipelineStateSnapshot st_brake{};
    st_brake.brake_strength_q15 = 12000u;

    INF_BENCH_RUN("modulation_floating", kIter, per_iter_ns,
        [&](unsigned long /*i*/) {
            mod::inf_esc_core_motor_modulation_step(nullptr, &st_floating, &f);
        });
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 500);

    INF_BENCH_RUN("modulation_drive", kIter, per_iter_ns,
        [&](unsigned long /*i*/) {
            mod::inf_esc_core_motor_modulation_step(nullptr, &st_drive, &f);
        });
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 500);

    INF_BENCH_RUN("modulation_brake", kIter, per_iter_ns,
        [&](unsigned long /*i*/) {
            mod::inf_esc_core_motor_modulation_step(nullptr, &st_brake, &f);
        });
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 500);

    // Alternating: worst-case branch predictor; rotates through three modes.
    motor_api::PipelineStateSnapshot* table[3] = {
        &st_floating, &st_drive, &st_brake
    };
    INF_BENCH_RUN("modulation_alternating", kIter, per_iter_ns,
        [&](unsigned long i) {
            mod::inf_esc_core_motor_modulation_step(nullptr, table[i % 3u], &f);
        });
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 600);

    INF_TEST_MAIN_RETURN();
}
