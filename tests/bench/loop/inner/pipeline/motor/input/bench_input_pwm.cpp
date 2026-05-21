/**
 * @file bench_input_pwm.cpp
 * @brief Microbenchmarks for the PWM motor input backend (Core).
 *
 * Three hot-path scenarios:
 *   - command_q15  (single accessor, slot-racing inner loop reads this)
 *   - flags        (single accessor)
 *   - make_snapshot (full per-tick read)
 *
 * BENCH lines are CSV-parseable for trend tracking. Final cycle budgets
 * come from the ARM Docker bench runs.
 *
 * [placeholder-version: bench_input_pwm.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_input.hpp>
#include <support/inf_test_runner.hpp>

#if defined(INF_ESC_TEST_INPUT_PROFILE_PWM)

#include <support/mock_hal_pwm.hpp>

namespace api_input = inf_esc_core::loop::inner::pipeline::motor::api::input;
namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

int main() {
    INF_TEST_CASE("bench_input_pwm");
    inf_test::mock_hal_pwm::reset();
    api_input::init();
    inf_test::mock_hal_pwm::set_throttle_q15(20000u);
    inf_test::mock_hal_pwm::set_flags(0x05u);

    constexpr unsigned long kIter = 200000ul;
    double per_iter_ns = 0.0;

    INF_BENCH_RUN("input_pwm_command_q15", kIter, per_iter_ns,
        [](unsigned long /*i*/) {
            (void)api_input::command_q15();
        });
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 500);

    INF_BENCH_RUN("input_pwm_flags", kIter, per_iter_ns,
        [](unsigned long /*i*/) {
            (void)api_input::flags();
        });
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 500);

    INF_BENCH_RUN("input_pwm_make_snapshot", kIter, per_iter_ns,
        [](unsigned long /*i*/) {
            motor_api::InputSnapshot s{};
            api_input::make_snapshot(s);
        });
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 1000);

    INF_TEST_MAIN_RETURN();
}

#else

int main() { return 0; }

#endif
