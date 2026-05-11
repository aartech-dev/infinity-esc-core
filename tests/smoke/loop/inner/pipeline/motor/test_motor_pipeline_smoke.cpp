/**
 * @file test_motor_pipeline_smoke.cpp
 * @brief Smoke test for the motor pipeline orchestrator (Core).
 *
 * 4096 ticks of pseudo-random drive / brake / safety combinations to
 * surface crashes, infinite loops or invariant breaks in the orchestrator
 * dispatch logic. Field-level semantics belong to the unit suite.
 *
 * [placeholder-version: test_motor_pipeline_smoke.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_pipeline_snapshots.hpp>
#include <inf_esc_core/loop/common/adc/input/api_adc_input.hpp>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <support/inf_test_runner.hpp>
#include <support/mock_apply_actuation.hpp>
#include <support/mock_motor_control_update.hpp>
#include <support/mock_hal_observer.hpp>
#include <support/mock_hal_pwm.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;
namespace adc_api = inf_esc_core::loop::common::adc::input::api;

extern "C" motor_api::u8 inf_esc_core_motor_pipeline_tick(
    const adc_api::AdcInputSnapshot* adc_sn,
    inf_esc_core::base::u8 safety_action_raw) noexcept;

extern "C" void inf_esc_core_motor_pipeline_init() noexcept;

int main() {
    INF_TEST_CASE("motor_pipeline_smoke");

    inf_test::mock_apply_actuation::reset();
    inf_test::mock_motor_control_update::reset();
    inf_test::mock_hal_observer::reset();
    inf_test::mock_hal_pwm::reset();
    inf_esc_core_motor_pipeline_init();
    inf_test::mock_motor_control_update::set_override(true);

    inf_esc_core::base::u32 seed = 0x1234ABCDu;
    auto next = [&seed]() noexcept {
        seed = seed * 1103515245u + 12345u;
        return seed;
    };

    constexpr unsigned kTicks = 4096u;
    for (unsigned i = 0; i < kTicks; ++i) {
        // Spread inputs over the full envelope.
        inf_test::mock_motor_control_update::set_drive_q15(
            static_cast<motor_api::u16>(next() & 0x7FFFu));
        inf_test::mock_motor_control_update::set_brake_strength_q15(
            (next() & 0x07u) == 0u
                ? static_cast<motor_api::u16>(next() & 0x7FFFu)
                : 0u);

        adc_api::AdcInputSnapshot adc{};
        adc.vbus_raw = static_cast<motor_api::u16>(next() & 0x0FFFu);

        const auto raw_safety = static_cast<motor_api::u8>(next() & 0x03u);
        const auto returned = inf_esc_core_motor_pipeline_tick(&adc, raw_safety);

        // Returned action must be one of allow / derate / cutoff.
        INF_TEST_REQUIRE(returned <= 2u);

        const auto& f = inf_test::mock_apply_actuation::last_frame();
        INF_TEST_REQUIRE(f.mode == motor_api::ActuationMode::floating
            || f.mode == motor_api::ActuationMode::drive
            || f.mode == motor_api::ActuationMode::brake);
        INF_TEST_REQUIRE(f.duty_q15 <= 32767u);
    }

    INF_TEST_MAIN_RETURN();
}
