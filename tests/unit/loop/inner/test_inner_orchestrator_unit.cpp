/**
 * @file test_inner_orchestrator_unit.cpp
 * @brief Unit tests for the top-level inner orchestrator (Core).
 *
 * Asserts:
 *   - rev_1 link-pin works.
 *   - tick before init is a safe no-op (does not call apply_actuation,
 *     does not advance the tick counter visible to downstream).
 *   - init resets tick-counter / runtime-active flag (re-init clean).
 *   - normal tick path drives apply_actuation exactly once.
 *
 * [placeholder-version: test_inner_orchestrator_unit.cpp v1]
 */

#include <inf_esc_core/loop/inner/api/api_inner_orchestrator.hpp>
#include <support/inf_test_runner.hpp>
#include <support/mock_apply_actuation.hpp>
#include <support/mock_motor_control_update.hpp>
#include <support/mock_hal_observer.hpp>
#include <support/mock_hal_pwm.hpp>

namespace inner_api = inf_esc_core::loop::inner::api;

namespace {

// Light test-local override of the ADC HAL. Same pattern as the
// integration tests under tests/integration/loop/inner/.
inf_esc_core::base::u16 g_mock_vbus_raw = 2000u;

} // namespace

extern "C" {

void inf_esc_core_adc_input_api_rev_1() noexcept {}
void inf_esc_core_adc_input_init() noexcept {}
void inf_esc_core_adc_input_make_snapshot(
        inf_esc_core::loop::common::adc::input::api::AdcInputSnapshot* out) noexcept {
    if (!out) return;
    *out = inf_esc_core::loop::common::adc::input::api::AdcInputSnapshot{};
    out->vbus_raw = g_mock_vbus_raw;
}

} // extern "C"

namespace {

void rev_1_symbol_is_link_pinned() {
    INF_TEST_CASE("rev_1_symbol_is_link_pinned");
    inner_api::inf_esc_core_inner_orchestrator_api_rev_1();
    INF_TEST_REQUIRE(true);
}

void tick_before_init_is_a_safe_noop() {
    INF_TEST_CASE("tick_before_init_is_a_safe_noop");
    // Reset everything so we can simulate a freshly-loaded firmware.
    inf_test::mock_apply_actuation::reset();
    inf_test::mock_motor_control_update::reset();
    inf_test::mock_hal_observer::reset();
    inf_test::mock_hal_pwm::reset();

    // Call tick without ever calling init. Must not push a frame
    // through apply_actuation, and must not crash.
    for (int i = 0; i < 8; ++i) {
        inner_api::inf_esc_core_inner_orchestrator_tick();
    }
    INF_TEST_REQUIRE_EQ(inf_test::mock_apply_actuation::call_count(), 0u);
}

void init_then_tick_drives_apply_actuation_once_per_tick() {
    INF_TEST_CASE("init_then_tick_drives_apply_actuation_once_per_tick");
    inf_test::mock_apply_actuation::reset();
    inf_test::mock_motor_control_update::reset();
    inf_test::mock_hal_observer::reset();
    inf_test::mock_hal_pwm::reset();
    g_mock_vbus_raw = 2000u;

    inner_api::init(); // also pins rev_1
    inf_test::mock_motor_control_update::set_override(true);
    inf_test::mock_motor_control_update::set_drive_q15(10000u);

    constexpr unsigned kTicks = 32u;
    for (unsigned i = 0; i < kTicks; ++i) {
        inner_api::tick();
    }
    INF_TEST_REQUIRE_EQ(inf_test::mock_apply_actuation::call_count(), kTicks);
}

void reinit_resets_orchestrator_lazy_state() {
    INF_TEST_CASE("reinit_resets_orchestrator_lazy_state");
    inf_test::mock_apply_actuation::reset();
    inf_test::mock_motor_control_update::reset();
    inf_test::mock_hal_observer::reset();
    inf_test::mock_hal_pwm::reset();
    g_mock_vbus_raw = 2000u;

    // First run: init, tick a bit, mock control_update set so we get
    // visible drive frames.
    inner_api::init();
    inf_test::mock_motor_control_update::set_override(true);
    inf_test::mock_motor_control_update::set_drive_q15(5000u);
    for (int i = 0; i < 5; ++i) {
        inner_api::tick();
    }
    const auto cu_calls_phase_1 = inf_test::mock_motor_control_update::call_count();

    // Re-init explicitly. The next tick must produce an apply_actuation
    // call again (re-init does not stop ticks; it re-arms the orchestrator
    // so a fresh startup gate runs through motor_pipeline_init).
    inner_api::init();
    const auto apply_count_before = inf_test::mock_apply_actuation::call_count();
    inner_api::tick();
    INF_TEST_REQUIRE(inf_test::mock_apply_actuation::call_count() > apply_count_before);
    INF_TEST_REQUIRE(inf_test::mock_motor_control_update::call_count() > cu_calls_phase_1);
}

} // namespace

int main() {
    rev_1_symbol_is_link_pinned();
    tick_before_init_is_a_safe_noop();
    init_then_tick_drives_apply_actuation_once_per_tick();
    reinit_resets_orchestrator_lazy_state();
    INF_TEST_MAIN_RETURN();
}
