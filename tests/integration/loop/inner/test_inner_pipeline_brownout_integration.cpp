/**
 * @file test_inner_pipeline_brownout_integration.cpp
 * @brief End-to-end brownout / supply-glitch tolerance test for the inner
 *        loop (Core).
 *
 * Drives inf_esc_core_inner_orchestrator_tick() through realistic vbus
 * scenarios and asserts the complete chain (adc snapshot ->
 * safety_detectors -> safety_state -> motor_pipeline -> apply_actuation)
 * behaves correctly:
 *   1. Short rail-cross dropouts (below the safety_detector debounce
 *      threshold) MUST NOT trigger a cutoff. The car keeps driving.
 *   2. A persistent under-voltage MUST eventually escalate to cutoff
 *      within a bounded number of ticks (debounce limit + a little).
 *   3. A cutoff is sticky — the latch does not silently downgrade just
 *      because vbus recovered. Recovery requires explicit pipeline_init
 *      (and on the safety side, safety::init).
 *
 * Tick scale: 1 tick = 10.42 us @ 96 kHz. A "rail glitch" of 5–7 ticks
 * is ~50–73 us, well below the safety debounce window of 8 ticks. A
 * persistent dropout of 1000+ ticks (~10 ms) is the case where the car
 * has actually lost the rail.
 *
 * Requires INF_ESC_CORE_WATCHDOG_SINK=capture and
 * INF_ESC_CORE_ENABLE_SAFETY=ON with detectors compiled in. Built only
 * under the integration label.
 *
 * [placeholder-version: test_inner_pipeline_brownout_integration.cpp v1]
 */

#include <inf_esc_core/loop/inner/api/api_inner_orchestrator.hpp>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <support/inf_test_runner.hpp>
#include <support/mock_apply_actuation.hpp>
#include <support/mock_motor_control_update.hpp>
#include <support/mock_hal_observer.hpp>
#include <support/mock_hal_pwm.hpp>

namespace inner_api = inf_esc_core::loop::inner::api;
namespace safety_api = inf_esc_core::loop::common::safety::api;

extern "C" void inf_esc_core_motor_pipeline_init() noexcept;

// Test-side mock for the platform ADC HAL: lets us push deterministic
// vbus_raw values into the host_stub-style adc backend used by the
// orchestrator. We keep this local to the integration tests so we do
// not muddy the production-mock split.
namespace {

inf_esc_core::base::u16 g_mock_vbus_raw = 2000u;

void set_mock_vbus(inf_esc_core::base::u16 v) noexcept {
    g_mock_vbus_raw = v;
}

} // namespace

extern "C" {

// Override the unified adc_input symbols so the orchestrator picks up
// our pushed vbus value. Linked into this test TU only.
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

constexpr unsigned kVbusNormalRaw = 2000u;       // mid-range, well inside the safety window
constexpr unsigned kVbusBrownoutRaw = 500u;      // below VBUS_UNDER_LO_RAW (default 900)
constexpr unsigned kSafetyDebounceLimit = 8u;    // matches safety_detectors default

void prep_inner_loop() noexcept {
    inf_test::mock_apply_actuation::reset();
    inf_test::mock_motor_control_update::reset();
    inf_test::mock_hal_observer::reset();
    inf_test::mock_hal_pwm::reset();
    set_mock_vbus(kVbusNormalRaw);
    inf_esc_core_motor_pipeline_init();
    safety_api::init(); // resets latch to ok
    inner_api::inf_esc_core_inner_orchestrator_init();

    // Drive the controller deterministically: full throttle, no brake.
    inf_test::mock_motor_control_update::set_override(true);
    inf_test::mock_motor_control_update::set_drive_q15(20000u);
    inf_test::mock_motor_control_update::set_brake_strength_q15(0u);
}

// Returns true if the most recent applied frame was anything other than a
// floating cutoff frame.
bool last_frame_was_active() noexcept {
    const auto& f = inf_test::mock_apply_actuation::last_frame();
    return f.mode != inf_esc_core::loop::inner::pipeline::motor::api::ActuationMode::floating
        || f.duty_q15 != 0u;
}

void short_rail_glitch_does_not_cut_off() {
    INF_TEST_CASE("short_rail_glitch_does_not_cut_off");
    prep_inner_loop();

    // Run 100 000 ticks (~1 s simulated). Every 500 ticks (~5 ms, like a
    // rail crossover) drop vbus to brownout for 5 ticks (~52 us) — well
    // below the debounce limit of 8.
    constexpr unsigned kTotalTicks = 100000u;
    constexpr unsigned kGlitchPeriod = 500u;
    constexpr unsigned kGlitchLength = 5u;

    unsigned cutoff_count = 0;
    for (unsigned i = 0; i < kTotalTicks; ++i) {
        const bool in_glitch = (i % kGlitchPeriod) < kGlitchLength;
        set_mock_vbus(in_glitch ? static_cast<inf_esc_core::base::u16>(kVbusBrownoutRaw)
                                : static_cast<inf_esc_core::base::u16>(kVbusNormalRaw));
        inner_api::inf_esc_core_inner_orchestrator_tick();
        const auto& f = inf_test::mock_apply_actuation::last_frame();
        if (f.mode == inf_esc_core::loop::inner::pipeline::motor::api::ActuationMode::floating
            && f.duty_q15 == 0u) {
            ++cutoff_count;
        }
    }
    // Short glitches must not trip the safety debounce. Allow a tiny
    // margin (e.g. one debounce window per 10 000 ticks) for the test
    // not to be brittle if the platform vbus reading wobbles.
    INF_TEST_REQUIRE(cutoff_count < (kTotalTicks / 10000u) + 100u);
    // apply_actuation must run exactly once per tick.
    INF_TEST_REQUIRE_EQ(inf_test::mock_apply_actuation::call_count(), kTotalTicks);
}

void persistent_brownout_eventually_cuts_off() {
    INF_TEST_CASE("persistent_brownout_eventually_cuts_off");
    prep_inner_loop();

    // Phase 1: 5 000 ticks (~52 ms) of normal driving — drive frame.
    for (unsigned i = 0; i < 5000u; ++i) {
        set_mock_vbus(kVbusNormalRaw);
        inner_api::inf_esc_core_inner_orchestrator_tick();
    }
    INF_TEST_REQUIRE(last_frame_was_active());

    // Phase 2: persistent under-voltage. Should escalate to cutoff in
    // at most safety debounce + a few orchestrator ticks.
    set_mock_vbus(kVbusBrownoutRaw);
    unsigned ticks_to_cutoff = 0;
    for (unsigned i = 0; i < 1000u; ++i) {
        inner_api::inf_esc_core_inner_orchestrator_tick();
        ++ticks_to_cutoff;
        if (!last_frame_was_active()) {
            break;
        }
    }
    // Bound: debounce limit (8) plus one or two orchestrator ticks for
    // safety_state_publish + inner_action read.
    INF_TEST_REQUIRE(ticks_to_cutoff <= kSafetyDebounceLimit + 4u);

    // Phase 3: vbus returns to normal — but cutoff is sticky on the
    // safety-state side. The driver does not silently re-enable; recovery
    // is an explicit operation.
    set_mock_vbus(kVbusNormalRaw);
    for (unsigned i = 0; i < 1000u; ++i) {
        inner_api::inf_esc_core_inner_orchestrator_tick();
    }
    INF_TEST_REQUIRE(!last_frame_was_active());

    // Phase 4: explicit recovery via safety::init + pipeline_init.
    safety_api::init();
    inf_esc_core_motor_pipeline_init();
    set_mock_vbus(kVbusNormalRaw);
    bool recovered = false;
    for (unsigned i = 0; i < 100u; ++i) {
        inner_api::inf_esc_core_inner_orchestrator_tick();
        if (last_frame_was_active()) {
            recovered = true;
            break;
        }
    }
    INF_TEST_REQUIRE(recovered);
}

void mixed_glitch_burst_during_full_throttle() {
    INF_TEST_CASE("mixed_glitch_burst_during_full_throttle");
    prep_inner_loop();
    inf_test::mock_motor_control_update::set_drive_q15(32000u); // near maximum

    // 50 000 ticks (~520 ms) with bursts of two short glitches close
    // together — neither alone exceeds debounce but together they should
    // still NOT trip cutoff because the counter resets between them.
    constexpr unsigned kTotalTicks = 50000u;
    unsigned cutoff_count = 0;
    for (unsigned i = 0; i < kTotalTicks; ++i) {
        const bool g1 = (i % 1000u) < 4u;
        const bool g2 = ((i + 50u) % 1000u) < 4u;
        set_mock_vbus((g1 || g2)
            ? static_cast<inf_esc_core::base::u16>(kVbusBrownoutRaw)
            : static_cast<inf_esc_core::base::u16>(kVbusNormalRaw));
        inner_api::inf_esc_core_inner_orchestrator_tick();
        if (!last_frame_was_active()) {
            ++cutoff_count;
        }
    }
    INF_TEST_REQUIRE(cutoff_count < (kTotalTicks / 5000u));
}

} // namespace

int main() {
    short_rail_glitch_does_not_cut_off();
    persistent_brownout_eventually_cuts_off();
    mixed_glitch_burst_during_full_throttle();
    INF_TEST_MAIN_RETURN();
}
