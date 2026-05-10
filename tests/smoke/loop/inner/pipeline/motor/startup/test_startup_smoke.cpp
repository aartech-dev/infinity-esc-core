/**
 * @file test_startup_smoke.cpp
 * @brief Smoke test for the motor startup module (Core, both backends).
 *
 * 4096 ticks across a mix of disabled / enabled configurations. The goal
 * is to surface crashes, infinite loops, or NULL-deref regressions; field-
 * level invariants are owned by the unit suite.
 *
 * [placeholder-version: test_startup_smoke.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/startup/sensorless/api/api_startup_sensorless.hpp>
#include <inf_esc_core/loop/inner/pipeline/api/api_pipeline_config.hpp>
#include <support/inf_test_runner.hpp>

namespace startup = inf_esc_core::loop::inner::pipeline::motor::startup::sensorless::api;
namespace motor = inf_esc_core::loop::inner::pipeline::motor::api;
namespace cfg_ns = inf_esc_core::loop::inner::pipeline::api;

int main() {
    INF_TEST_CASE("startup_smoke");

    startup::inf_esc_core_motor_startup_sensorless_init();

    cfg_ns::MotorStartupSensorlessConfig cfg{};
    cfg.startup_sensorless_flags = cfg_ns::kStartupSensorlessFlagEnable;
    cfg.startup_sensorless_align_ticks = 8u;
    cfg.startup_sensorless_align_duty_q15 = 800u;
    cfg.startup_sensorless_ramp_steps = 5u;
    cfg.startup_sensorless_duty_start_q15 = 500u;
    cfg.startup_sensorless_duty_end_q15 = 1500u;
    cfg.startup_sensorless_duty_step_q15 = 100u;
    cfg.startup_sensorless_comm_period_start_ticks = 4u;
    cfg.startup_sensorless_comm_period_end_ticks = 2u;
    cfg.startup_sensorless_comm_period_step_ticks = 1u;
    cfg.startup_sensorless_bemf_min_period_ticks = 1u;
    cfg.startup_sensorless_bemf_lock_count = 2u;
    cfg.startup_sensorless_bemf_timeout_ticks = 200u;

    motor::InputSnapshot in{};
    in.command_q15 = 1000u;
    motor::ControlSnapshot c{};
    c.drive_q15 = 1000u;
    motor::SensorsSnapshot s{};

    constexpr unsigned kTicks = 4096u;
    for (unsigned i = 0; i < kTicks; ++i) {
        motor::ActuationFrame frame{};
        startup::StartupSensorlessStatus st{};
        startup::inf_esc_core_motor_startup_sensorless_tick(
            &cfg, &in, &s, &c, nullptr, &frame, &st);

        // Periodically toggle command to exercise idle re-entry path.
        if ((i % 256u) == 0u) {
            in.command_q15 = (in.command_q15 != 0u) ? 0u : 1000u;
        }
        // Advance the sensor sector slowly to feed the bemf_lock detector.
        if ((i & 0x3u) == 0u) {
            s.sector_0_5 = static_cast<motor::u8>((s.sector_0_5 + 1u) % 6u);
        }

        // Every tick must produce a valid mode (not e.g. uninitialised).
        INF_TEST_REQUIRE(frame.mode == motor::ActuationMode::floating ||
                         frame.mode == motor::ActuationMode::drive ||
                         frame.mode == motor::ActuationMode::brake);
        // Duty must always remain in Q15 range.
        INF_TEST_REQUIRE(frame.duty_q15 <= 32767u);
    }

    INF_TEST_MAIN_RETURN();
}
