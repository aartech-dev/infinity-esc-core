/**
 * @file bench_motor_pipeline.cpp
 * @brief Microbenchmarks for the motor pipeline orchestrator (Core).
 *
 * Three hot-path scenarios:
 *   - allow + drive (steady-state happy path)
 *   - cutoff (safety override)
 *   - allow + zero drive (floating frame, full path)
 *
 * BENCH lines are CSV-parseable for trend tracking. Final cycle budgets
 * come from the ARM Docker bench runs.
 *
 * [placeholder-version: bench_motor_pipeline.cpp v1]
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
namespace safety_api = inf_esc_core::loop::common::safety::api;

extern "C" motor_api::u8 inf_esc_core_motor_pipeline_tick(
    const adc_api::AdcInputSnapshot* adc_sn,
    inf_esc_core::base::u8 safety_action_raw) noexcept;

extern "C" void inf_esc_core_motor_pipeline_init() noexcept;

int main() {
    INF_TEST_CASE("bench_motor_pipeline");

    inf_test::mock_apply_actuation::reset();
    inf_test::mock_motor_control_update::reset();
    inf_test::mock_hal_observer::reset();
    inf_test::mock_hal_pwm::reset();
    inf_esc_core_motor_pipeline_init();
    inf_test::mock_motor_control_update::set_override(true);

    constexpr unsigned long kIter = 100000ul;
    double per_iter_ns = 0.0;

    adc_api::AdcInputSnapshot adc{};
    adc.vbus_raw = 2000u;

    // 1) Steady-state allow + drive.
    inf_test::mock_motor_control_update::set_drive_q15(15000u);
    inf_test::mock_motor_control_update::set_brake_strength_q15(0u);
    INF_BENCH_RUN("motor_pipeline_allow_drive", kIter, per_iter_ns,
        [&](unsigned long /*i*/) {
            (void)inf_esc_core_motor_pipeline_tick(
                &adc,
                static_cast<motor_api::u8>(safety_api::SafetyAction::allow));
        });
    // Loose ceiling: orchestrator pulls in sensor observer + commutation +
    // modulation. Final budget validated on ARM target.
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 5000);

    // 2) Cutoff path (early-return after safety check).
    INF_BENCH_RUN("motor_pipeline_cutoff", kIter, per_iter_ns,
        [&](unsigned long /*i*/) {
            (void)inf_esc_core_motor_pipeline_tick(
                &adc,
                static_cast<motor_api::u8>(safety_api::SafetyAction::cutoff));
        });
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 1500);

    // 3) Floating-frame path (drive=0, brake=0, allow).
    inf_test::mock_motor_control_update::set_drive_q15(0u);
    inf_test::mock_motor_control_update::set_brake_strength_q15(0u);
    INF_BENCH_RUN("motor_pipeline_allow_floating", kIter, per_iter_ns,
        [&](unsigned long /*i*/) {
            (void)inf_esc_core_motor_pipeline_tick(
                &adc,
                static_cast<motor_api::u8>(safety_api::SafetyAction::allow));
        });
    INF_BENCH_REQUIRE_NS_PER_ITER(per_iter_ns, 5000);

    INF_TEST_MAIN_RETURN();
}
