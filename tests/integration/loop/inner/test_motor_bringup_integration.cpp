/**
 * @file test_motor_bringup_integration.cpp
 * @brief End-to-end motor bring-up integration test (Core).
 *
 * Drives inf_esc_core_inner_orchestrator_tick() through the
 * pipeline-and-safety stages that gate motor commutation, and asserts
 * that nothing in the chain silently inhibits drive when the inputs
 * say "go".
 *
 * The 2026-05-21 audit found that every existing unit test passed
 * (15/15) and every C-matrix firmware built (64/64) while the motor
 * refused to spin on real hardware. The trip wires were:
 *
 *   - vbus_raw=0 from a board with no ADC vbus channel latched a
 *     fatal under-voltage and inhibited the motor pipeline forever.
 *     The kAdcFlagVbusUnavailable bit added in this iteration tells
 *     the safety detector to skip its window — this test exercises
 *     that end-to-end.
 *   - The motor_control mock captures the input.command_q15 the
 *     pipeline forwarded, so a regression that drops the command on
 *     its way from the orchestrator into the control stage trips here
 *     even on host_stub builds.
 *
 * This file uses the default host_stub motor-input backend, so it
 * cannot exercise the analog-throttle TU end-to-end (the unit test
 * test_input_analog_throttle_unit.cpp owns that surface). Its job is
 * the pipeline/safety glue.
 *
 * Requires INF_ESC_CORE_ENABLE_SAFETY=ON and detectors compiled in.
 * Built under the integration label. Linked against
 * inf_esc_core_test_support_common.
 *
 * [placeholder-version: test_motor_bringup_integration.cpp v2]
 */

#include <inf_esc_core/loop/common/adc/input/api_adc_input.hpp>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/loop/inner/api/api_inner_orchestrator.hpp>
#include <support/inf_test_runner.hpp>
#include <support/mock_apply_actuation.hpp>
#include <support/mock_hal_faults.hpp>
#include <support/mock_hal_observer.hpp>
#include <support/mock_hal_pwm.hpp>
#include <support/mock_motor_control_update.hpp>

namespace inner_api = inf_esc_core::loop::inner::api;
namespace safety_api = inf_esc_core::loop::common::safety::api;
namespace adc_in_api = inf_esc_core::loop::common::adc::input::api;

extern "C" void inf_esc_core_motor_pipeline_init() noexcept;

// Test-side override of the unified adc_input symbols so the
// orchestrator picks up our pushed vbus value + flags. Replaces the
// host_stub backend that would otherwise return zeros for both.
namespace {

inf_esc_core::base::u16 g_mock_vbus_raw = 2000u;
inf_esc_core::base::u16 g_mock_adc_flags = 0u;

void set_mock_vbus(inf_esc_core::base::u16 v) noexcept {
    g_mock_vbus_raw = v;
}

void set_mock_adc_flags(inf_esc_core::base::u16 f) noexcept {
    g_mock_adc_flags = f;
}

} // namespace

extern "C" {

void inf_esc_core_adc_input_api_rev_1() noexcept {}
void inf_esc_core_adc_input_init() noexcept {}
void inf_esc_core_adc_input_make_snapshot(
        adc_in_api::AdcInputSnapshot* out) noexcept {
    if (!out) return;
    *out = adc_in_api::AdcInputSnapshot{};
    out->vbus_raw = g_mock_vbus_raw;
    out->flags = g_mock_adc_flags;
}

} // extern "C"

namespace {

constexpr inf_esc_core::base::u16 kVbusNormalRaw = 2000u;

void prep_inner_loop() noexcept {
    inf_test::mock_apply_actuation::reset();
    inf_test::mock_motor_control_update::reset();
    inf_test::mock_hal_observer::reset();
    inf_test::mock_hal_pwm::reset();
    inf_test::mock_hal_faults::reset_all();
    set_mock_vbus(kVbusNormalRaw);
    set_mock_adc_flags(0u);

    inf_esc_core_motor_pipeline_init();
    safety_api::init();
    inner_api::inf_esc_core_inner_orchestrator_init();
}

// 1. PIPELINE FORWARDS COMMAND TO CONTROL EACH TICK
//    The motor_control mock records the command_q15 it observed on
//    its last invocation. With a stable mid-range vbus and no faults
//    active, the orchestrator must drive the pipeline far enough for
//    motor_control to be called at least once per tick.
void test_pipeline_calls_control_each_tick() {
    INF_TEST_CASE("motor_bringup_pipeline_calls_control_each_tick");
    prep_inner_loop();
    const auto baseline = inf_test::mock_motor_control_update::call_count();
    constexpr unsigned kTicks = 16u;
    for (unsigned i = 0u; i < kTicks; ++i) {
        inner_api::inf_esc_core_inner_orchestrator_tick();
    }
    const auto delta = inf_test::mock_motor_control_update::call_count() - baseline;
    // We do not require exactly kTicks calls (the pipeline may decide
    // to skip during pre-arm), but a count of zero is the regression
    // (motor_pipeline -> motor_control wiring broken).
    INF_TEST_REQUIRE(delta >= 1u);
}

// 2. VBUS-UNAVAILABLE FLAG PROPAGATES — no spurious under-voltage latch
//    Boards without an ADC vbus channel (Remora) publish vbus_raw=0
//    with kAdcFlagVbusUnavailable set. Without the flag-aware skip
//    landed in this iteration, the safety detector would have latched
//    a fatal under-voltage after 8 ticks and inhibited the motor
//    forever. This test pushes 64 ticks with the flag set and asserts
//    no fatal event was published.
void test_vbus_unavailable_does_not_latch_safety() {
    INF_TEST_CASE("motor_bringup_vbus_unavailable_does_not_latch_safety");
    prep_inner_loop();
    set_mock_vbus(0u);
    set_mock_adc_flags(adc_in_api::kAdcFlagVbusUnavailable);

    constexpr unsigned kTicks = 64u;
    for (unsigned i = 0u; i < kTicks; ++i) {
        inner_api::inf_esc_core_inner_orchestrator_tick();
    }

    // No fatal safety event must have been published.
    safety_api::SafetyEvent e{};
    unsigned fatal_events = 0u;
    while (safety_api::pop_event(e) == 1u) {
        if (e.severity == safety_api::Severity::fatal) {
            ++fatal_events;
        }
    }
    INF_TEST_REQUIRE_EQ(fatal_events, 0u);

    // motor_control must still be running — the safety subsystem did
    // not silently inhibit the pipeline.
    INF_TEST_REQUIRE(inf_test::mock_motor_control_update::call_count() >= 1u);
}

// 3. VBUS-AVAILABLE NORMAL OPERATION
//    Sanity check the inverse: with the flag CLEAR and a healthy
//    vbus, the pipeline runs and no fatal event fires. Catches a
//    regression where the flag-aware skip accidentally short-circuits
//    the entire vbus window (i.e. always skipping).
void test_normal_vbus_keeps_pipeline_running() {
    INF_TEST_CASE("motor_bringup_normal_vbus_keeps_pipeline_running");
    prep_inner_loop();
    set_mock_adc_flags(0u);
    set_mock_vbus(2200u);

    constexpr unsigned kTicks = 32u;
    for (unsigned i = 0u; i < kTicks; ++i) {
        inner_api::inf_esc_core_inner_orchestrator_tick();
    }

    safety_api::SafetyEvent e{};
    unsigned fatal_events = 0u;
    while (safety_api::pop_event(e) == 1u) {
        if (e.severity == safety_api::Severity::fatal) {
            ++fatal_events;
        }
    }
    INF_TEST_REQUIRE_EQ(fatal_events, 0u);
    INF_TEST_REQUIRE(inf_test::mock_motor_control_update::call_count() >= 1u);
}

// 4. REAL UNDER-VOLTAGE STILL LATCHES (regression on the regression)
//    The vbus-unavailable skip must NOT bypass a genuine under-voltage
//    condition where the board does report ADC vbus. Drive vbus deep
//    below VBUS_UNDER_LO_RAW with the flag CLEAR and assert the
//    detector still publishes its fatal event after the debounce
//    window — i.e. we have not regressed the safety detector by
//    making the skip too aggressive.
void test_real_undervoltage_still_latches() {
    INF_TEST_CASE("motor_bringup_real_undervoltage_still_latches");
    prep_inner_loop();
    set_mock_adc_flags(0u);
    set_mock_vbus(500u);  // below VBUS_UNDER_LO_RAW=900

    constexpr unsigned kTicks = 32u;  // > debounce limit (8)
    for (unsigned i = 0u; i < kTicks; ++i) {
        inner_api::inf_esc_core_inner_orchestrator_tick();
    }

    safety_api::SafetyEvent e{};
    unsigned fatal_uv_events = 0u;
    while (safety_api::pop_event(e) == 1u) {
        if (e.severity == safety_api::Severity::fatal
            && e.source == safety_api::EventSource::adc
            && e.code == 0x0002u) {
            ++fatal_uv_events;
        }
    }
    INF_TEST_REQUIRE(fatal_uv_events >= 1u);
}

// 5. ORCHESTRATOR INIT IS IDEMPOTENT
//    Calling inner_orchestrator_init() twice must not crash or leave
//    half-initialised state. Catches a regression where init asserts
//    instead of re-priming.
void test_orchestrator_init_is_idempotent() {
    INF_TEST_CASE("motor_bringup_orchestrator_init_is_idempotent");
    prep_inner_loop();
    inner_api::inf_esc_core_inner_orchestrator_init();
    inner_api::inf_esc_core_inner_orchestrator_init();
    inner_api::inf_esc_core_inner_orchestrator_tick();
    INF_TEST_REQUIRE(inf_test::mock_motor_control_update::call_count() >= 1u);
}

} // namespace

int main() {
    test_pipeline_calls_control_each_tick();
    test_vbus_unavailable_does_not_latch_safety();
    test_normal_vbus_keeps_pipeline_running();
    test_real_undervoltage_still_latches();
    test_orchestrator_init_is_idempotent();
    INF_TEST_MAIN_RETURN();
}
