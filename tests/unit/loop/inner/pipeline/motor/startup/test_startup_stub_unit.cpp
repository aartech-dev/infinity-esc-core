/**
 * @file test_startup_stub_unit.cpp
 * @brief Unit tests for the startup stub backend (Core).
 *
 * Built only when INF_ESC_CORE_STARTUP_SENSORLESS=OFF (the stub is the
 * default mock TU for builds that have no sensorless support compiled in
 * as well as for host tests of unrelated code).
 *
 * [placeholder-version: test_startup_stub_unit.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/startup/sensorless/api/api_startup_sensorless.hpp>
#include <support/inf_test_runner.hpp>

#if defined(INF_ESC_TEST_STARTUP_BACKEND_STUB)

namespace startup = inf_esc_core::loop::inner::pipeline::motor::startup::sensorless::api;
namespace motor = inf_esc_core::loop::inner::pipeline::motor::api;
namespace cfg_ns = inf_esc_core::loop::inner::pipeline::api;

int main() {
    INF_TEST_CASE("startup_stub_returns_floating_idle");

    startup::inf_esc_core_motor_startup_sensorless_api_rev_1();
    startup::inf_esc_core_motor_startup_sensorless_init();

    cfg_ns::MotorStartupSensorlessConfig cfg{};
    cfg.startup_sensorless_flags = cfg_ns::kStartupSensorlessFlagEnable;
    motor::InputSnapshot in{};
    in.command_q15 = 1000u;
    motor::ControlSnapshot c{};
    c.drive_q15 = 1000u;

    motor::ActuationFrame frame{};
    // Pre-fill with non-defaults so we can verify the stub overwrites.
    frame.mode = motor::ActuationMode::drive;
    frame.duty_q15 = 0xBEEFu;

    startup::StartupSensorlessStatus st{};
    st.startup_sensorless_active = 1u;
    st.startup_sensorless_handoff_ready = 1u;

    startup::inf_esc_core_motor_startup_sensorless_tick(
        &cfg, &in, nullptr, &c, nullptr, &frame, &st);

    // Stub must not engage regardless of config — it always reports idle.
    INF_TEST_REQUIRE(frame.mode == motor::ActuationMode::floating);
    INF_TEST_REQUIRE_EQ(frame.duty_q15, 0u);
    INF_TEST_REQUIRE_EQ(st.startup_sensorless_active, 0u);
    INF_TEST_REQUIRE_EQ(st.startup_sensorless_handoff_ready, 0u);

    // NULL outputs do not crash.
    startup::inf_esc_core_motor_startup_sensorless_tick(
        &cfg, &in, nullptr, &c, nullptr, nullptr, nullptr);

    INF_TEST_MAIN_RETURN();
}

#else

int main() {
    return 0;
}

#endif
