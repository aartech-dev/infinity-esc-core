/**
 * @file bench_commutation_6step.cpp
 * @brief Microbenchmarks for the Core 6-step commutation scheme.
 *
 * Three hot-path scenarios:
 *   - single sector held constant (best-case branch predict)
 *   - rotating 0..5 (typical commutation)
 *   - NULL sensors (early-return safety arm)
 *
 * BENCH lines are CSV-parseable for trend tracking.
 *
 * [placeholder-version: bench_commutation_6step.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>
#include <support/inf_test_runner.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

int main() {
    INF_TEST_CASE("bench_commutation_6step");

    motor_api::inf_esc_core_motor_scheme_init();

    constexpr unsigned long kIter = 200000ul;
    double per_iter_ns = 0.0;

    motor_api::InputSnapshot in{};
    motor_api::ControlSnapshot c{};
    motor_api::ActuationFrame f{};

    // 1) Single sector — branch predictor stays warm on the same arm.
    {
        motor_api::SensorsSnapshot s{};
        s.sector_0_5 = 2;
        INF_BENCH_RUN("commutation_6step_fixed_sector", kIter, per_iter_ns,
            [&](unsigned long /*i*/) {
                motor_api::inf_esc_core_motor_scheme_step(&in, &s, &c, &f);
            });
        INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 500);
    }

    // 2) Rotating sectors 0..5 — typical commutation cycle.
    {
        motor_api::SensorsSnapshot sectors[6];
        for (motor_api::u8 i = 0; i < 6; ++i) {
            sectors[i].sector_0_5 = i;
        }
        INF_BENCH_RUN("commutation_6step_rotating", kIter, per_iter_ns,
            [&](unsigned long i) {
                const motor_api::SensorsSnapshot& s = sectors[i % 6u];
                motor_api::inf_esc_core_motor_scheme_step(&in, &s, &c, &f);
            });
        INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 600);
    }

    // 3) NULL sensors — safety early-return path.
    INF_BENCH_RUN("commutation_6step_null_sensors", kIter, per_iter_ns,
        [&](unsigned long /*i*/) {
            motor_api::inf_esc_core_motor_scheme_step(&in, nullptr, &c, &f);
        });
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 500);

    INF_TEST_MAIN_RETURN();
}
