/**
 * @file bench_startup.cpp
 * @brief Microbenchmarks for sensorless startup hot paths (Core).
 *
 * The motor startup module runs on every inner-loop tick during startup
 * and must complete well within the tick budget. This bench measures
 * each state's per-tick cost so trend curves can detect regressions.
 *
 * Tied to the sensorless backend; under stub builds this self-passes.
 *
 * [placeholder-version: bench_startup.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/startup/sensorless/api/api_startup_sensorless.hpp>
#include <inf_esc_core/loop/inner/pipeline/api/api_pipeline_config.hpp>
#include <support/inf_test_runner.hpp>
#include <support/mock_motor_scheme_step.hpp>

#if defined(INF_ESC_TEST_STARTUP_BACKEND_SENSORLESS)

namespace startup = inf_esc_core::loop::inner::pipeline::motor::startup::sensorless::api;
namespace motor = inf_esc_core::loop::inner::pipeline::motor::api;
namespace cfg_ns = inf_esc_core::loop::inner::pipeline::api;

namespace {

cfg_ns::MotorStartupSensorlessConfig make_cfg(motor::u16 align_ticks,
                                              motor::u16 ramp_steps,
                                              motor::u16 bemf_count) noexcept {
    cfg_ns::MotorStartupSensorlessConfig c{};
    c.startup_sensorless_flags = cfg_ns::kStartupSensorlessFlagEnable;
    c.startup_sensorless_align_ticks = align_ticks;
    c.startup_sensorless_align_duty_q15 = 1000u;
    c.startup_sensorless_ramp_steps = ramp_steps;
    c.startup_sensorless_duty_start_q15 = 500u;
    c.startup_sensorless_duty_end_q15 = 2000u;
    c.startup_sensorless_duty_step_q15 = 100u;
    c.startup_sensorless_comm_period_start_ticks = 4u;
    c.startup_sensorless_comm_period_end_ticks = 2u;
    c.startup_sensorless_comm_period_step_ticks = 1u;
    c.startup_sensorless_bemf_min_period_ticks = 1u;
    c.startup_sensorless_bemf_lock_count = bemf_count;
    c.startup_sensorless_bemf_timeout_ticks = 100000u;
    return c;
}

} // namespace

int main() {
    INF_TEST_CASE("bench_startup");

    constexpr unsigned long kIter = 100000ul;
    double per_iter_ns = 0.0;

    motor::InputSnapshot in{};
    in.command_q15 = 1000u;
    motor::ControlSnapshot c{};
    c.drive_q15 = 1000u;
    motor::SensorsSnapshot s{};

    // 1) Idle / disabled-config tick (early-return path).
    {
        cfg_ns::MotorStartupSensorlessConfig cfg{}; // flag=0 -> disabled
        startup::inf_esc_core_motor_startup_sensorless_init();
        INF_BENCH_RUN("startup_tick_disabled", kIter, per_iter_ns,
            [&](unsigned long /*i*/) {
                motor::ActuationFrame frame{};
                startup::StartupSensorlessStatus st{};
                startup::inf_esc_core_motor_startup_sensorless_tick(
                    &cfg, &in, &s, &c, nullptr, &frame, &st);
            });
        INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 1000);
    }

    // 2) Align state — held by setting a very large align_ticks so the loop
    //    stays in align across all bench iterations.
    {
        const auto cfg = make_cfg(0xFFFFu, 1u, 1u);
        startup::inf_esc_core_motor_startup_sensorless_init();
        // Prime to align by issuing one tick.
        {
            motor::ActuationFrame frame{};
            startup::StartupSensorlessStatus st{};
            startup::inf_esc_core_motor_startup_sensorless_tick(
                &cfg, &in, &s, &c, nullptr, &frame, &st);
        }
        inf_test::mock_scheme::reset();
        INF_BENCH_RUN("startup_tick_align", kIter, per_iter_ns,
            [&](unsigned long /*i*/) {
                motor::ActuationFrame frame{};
                startup::StartupSensorlessStatus st{};
                startup::inf_esc_core_motor_startup_sensorless_tick(
                    &cfg, &in, &s, &c, nullptr, &frame, &st);
            });
        INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 2500);
    }

    // 3) open_loop state — small align so we land in open_loop fast, then
    //    keep ramp_steps very large so we stay there for the whole bench.
    {
        const auto cfg = make_cfg(1u, 0xFFFFu, 1u);
        startup::inf_esc_core_motor_startup_sensorless_init();
        // Drive a few ticks to clear align and enter open_loop.
        for (int i = 0; i < 4; ++i) {
            motor::ActuationFrame frame{};
            startup::StartupSensorlessStatus st{};
            startup::inf_esc_core_motor_startup_sensorless_tick(
                &cfg, &in, &s, &c, nullptr, &frame, &st);
        }
        INF_BENCH_RUN("startup_tick_open_loop", kIter, per_iter_ns,
            [&](unsigned long /*i*/) {
                motor::ActuationFrame frame{};
                startup::StartupSensorlessStatus st{};
                startup::inf_esc_core_motor_startup_sensorless_tick(
                    &cfg, &in, &s, &c, nullptr, &frame, &st);
            });
        INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 3000);
    }

    INF_TEST_MAIN_RETURN();
}

#else

int main() {
    // Stub backend; bench self-passes.
    return 0;
}

#endif
