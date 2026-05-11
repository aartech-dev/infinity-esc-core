/**
 * @file test_sensors_observer_stub_unit.cpp
 * @brief Unit tests for the host-stub sensors backend (Core).
 *
 * Built only when INF_ESC_CORE_SENSORS_BACKEND=observer_stub.
 *
 * [placeholder-version: test_sensors_observer_stub_unit.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_sensors.hpp>
#include <support/inf_test_runner.hpp>

#if defined(INF_ESC_TEST_SENSORS_BACKEND_OBSERVER_STUB)

namespace api_sensors = inf_esc_core::loop::inner::pipeline::motor::api::sensors;
namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

int main() {
    INF_TEST_CASE("sensors_observer_stub_returns_zero_baseline");
    api_sensors::init();
    INF_TEST_REQUIRE_EQ(api_sensors::sector_0_5(), 0u);
    INF_TEST_REQUIRE_EQ(api_sensors::flags(), 0u);
    INF_TEST_REQUIRE_EQ(api_sensors::angle_q16(), 0u);
    INF_TEST_REQUIRE_EQ(api_sensors::angle_valid(), 0u);

    motor_api::SensorsSnapshot snap{};
    snap.sector_0_5 = 99; // pre-fill should be overwritten
    api_sensors::make_snapshot(snap);
    INF_TEST_REQUIRE_EQ(snap.sector_0_5, 0u);
    INF_TEST_REQUIRE_EQ(snap.flags, 0u);
    INF_TEST_REQUIRE_EQ(snap.angle_q16, 0u);
    INF_TEST_REQUIRE_EQ(snap.angle_valid, 0u);

    api_sensors::detail::inf_esc_core_motor_sensors_api_rev_1();
    api_sensors::detail::inf_esc_core_motor_sensors_api_rev_2();

    INF_TEST_MAIN_RETURN();
}

#else

int main() {
    return 0;
}

#endif
