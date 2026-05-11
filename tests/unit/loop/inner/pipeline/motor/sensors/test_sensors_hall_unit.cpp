/**
 * @file test_sensors_hall_unit.cpp
 * @brief Unit tests for the hall sensors backend (Core).
 *
 * Built only when INF_ESC_CORE_SENSORS_BACKEND=hall. Uses the test-side
 * mock_hal_sensors to feed sector and flag values to the backend.
 *
 * [placeholder-version: test_sensors_hall_unit.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_sensors.hpp>
#include <support/inf_test_runner.hpp>
#include <support/mock_hal_sensors.hpp>

#if defined(INF_ESC_TEST_SENSORS_BACKEND_HALL)

namespace api_sensors = inf_esc_core::loop::inner::pipeline::motor::api::sensors;
namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

int main() {
    INF_TEST_CASE("sensors_hall_delegates_to_hal");
    inf_test::mock_hal_sensors::reset();
    api_sensors::init();

    for (motor_api::u8 sec = 0; sec < 6; ++sec) {
        inf_test::mock_hal_sensors::set_sector(sec);
        INF_TEST_REQUIRE_EQ(api_sensors::sector_0_5(), sec);
    }

    inf_test::mock_hal_sensors::set_flags(0xBEEF);
    INF_TEST_REQUIRE_EQ(api_sensors::flags(), 0xBEEFu);

    // Hall does not provide a continuous angle in the current API rev.
    INF_TEST_REQUIRE_EQ(api_sensors::angle_q16(), 0u);
    INF_TEST_REQUIRE_EQ(api_sensors::angle_valid(), 0u);

    api_sensors::detail::inf_esc_core_motor_sensors_api_rev_1();
    api_sensors::detail::inf_esc_core_motor_sensors_api_rev_2();

    INF_TEST_MAIN_RETURN();
}

#else

int main() {
    return 0;
}

#endif
