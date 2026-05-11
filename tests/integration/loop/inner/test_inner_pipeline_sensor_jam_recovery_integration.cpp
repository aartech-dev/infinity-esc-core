/**
 * @file test_inner_pipeline_sensor_jam_recovery_integration.cpp
 * @brief End-to-end recovery test for the inner loop when the rotor
 *        position estimate stalls during a run.
 *
 * Scenario: the observer / commutation layer suddenly stops reporting
 * sector changes (sensor "jam" — the most common physical cause is a
 * brief loss of phase reference or a transient ADC issue). The motor
 * pipeline must:
 *   1. Keep the orchestrator tick alive (no infinite loop, no fault
 *      state lock-up at the orchestrator level).
 *   2. Continue producing valid frames (mode in {floating, drive, brake},
 *      duty in Q15 range) on every tick.
 *   3. Recover cleanly when the explicit re-init API is called and the
 *      observer starts reporting valid sector changes again.
 *
 * Tick scale: 1 tick = 10.42 us @ 96 kHz. The "jam" phase below is
 * 50 000 ticks (~520 ms) — well over a typical race lap on the slow
 * end of the speed envelope.
 *
 * [placeholder-version: test_inner_pipeline_sensor_jam_recovery_integration.cpp v1]
 */

#include <inf_esc_core/loop/inner/api/api_inner_orchestrator.hpp>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/sensors/detail/api_platform_observer.hpp>
#include <support/inf_test_runner.hpp>
#include <support/mock_apply_actuation.hpp>
#include <support/mock_motor_control_update.hpp>
#include <support/mock_hal_observer.hpp>
#include <support/mock_hal_pwm.hpp>

namespace inner_api = inf_esc_core::loop::inner::api;
namespace safety_api = inf_esc_core::loop::common::safety::api;
namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;
namespace obs_detail = inf_esc_core::loop::inner::pipeline::motor::sensors::detail;

extern "C" void inf_esc_core_motor_pipeline_init() noexcept;

namespace {

// Light test-local override of the platform ADC HAL — same trick as the
// brownout test. Keeps vbus stable so the safety side does not interfere.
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

// Push a deterministic v_alpha / v_beta pattern that excites the
// observer PLL into rotating sectors. The amplitude is comfortable.
void push_rotating_sample(float t_seconds, float fe_hz) noexcept {
    constexpr float kTwoPi = 6.28318530717958647692f;
    obs_detail::ObserverSample s{};
    const float w = kTwoPi * fe_hz * t_seconds;
    // Use a coarse polynomial sin/cos approximation here just to push
    // signals — exact accuracy is not the point of this recovery test.
    // We rely on linearised motion in the test horizon.
    auto rough_sin = [](float x) noexcept {
        constexpr float kPi = 3.14159265358979323846f;
        constexpr float kTwoPiL = 2.0f * kPi;
        while (x >= kTwoPiL) x -= kTwoPiL;
        while (x < 0.0f)     x += kTwoPiL;
        const float xpix = (x <= kPi) ? x * (kPi - x) : -(x - kPi) * (kTwoPiL - x);
        return (16.0f * xpix) / (5.0f * kPi * kPi - 4.0f * (xpix < 0.0f ? -xpix : xpix));
    };
    s.v_alpha = 5.0f * rough_sin(w + kTwoPi * 0.25f); // cos(w)
    s.v_beta  = 5.0f * rough_sin(w);
    s.vbus = 12.0f;
    s.dt_s = 1.0e-5f; // 100 kHz simulated tick rate
    inf_test::mock_hal_observer::set_sample(s);
}

void push_jammed_sample() noexcept {
    obs_detail::ObserverSample s{};
    // No excitation, no dt -> observer cannot advance theta.
    s.v_alpha = 0.0f;
    s.v_beta = 0.0f;
    s.vbus = 12.0f;
    s.dt_s = 0.0f;
    inf_test::mock_hal_observer::set_sample(s);
}

bool frame_is_valid(const motor_api::ActuationFrame& f) noexcept {
    if (f.duty_q15 > 32767u) return false;
    return f.mode == motor_api::ActuationMode::floating
        || f.mode == motor_api::ActuationMode::drive
        || f.mode == motor_api::ActuationMode::brake;
}

void prep_inner_loop() noexcept {
    inf_test::mock_apply_actuation::reset();
    inf_test::mock_motor_control_update::reset();
    inf_test::mock_hal_observer::reset();
    inf_test::mock_hal_pwm::reset();
    g_mock_vbus_raw = 2000u;
    inf_esc_core_motor_pipeline_init();
    safety_api::init();
    inner_api::inf_esc_core_inner_orchestrator_init();
    inf_test::mock_motor_control_update::set_override(true);
    inf_test::mock_motor_control_update::set_drive_q15(20000u);
    inf_test::mock_motor_control_update::set_brake_strength_q15(0u);
}

void orchestrator_keeps_running_through_sensor_jam() {
    INF_TEST_CASE("orchestrator_keeps_running_through_sensor_jam");
    prep_inner_loop();

    // Phase 1: 10 000 ticks normal driving.
    constexpr float kFeHz = 50.0f;
    constexpr float kDt = 1.0e-5f;
    float t = 0.0f;
    for (unsigned i = 0; i < 10000u; ++i) {
        push_rotating_sample(t, kFeHz);
        inner_api::inf_esc_core_inner_orchestrator_tick();
        t += kDt;
    }
    const auto frames_after_phase1 = inf_test::mock_apply_actuation::call_count();
    INF_TEST_REQUIRE_EQ(frames_after_phase1, 10000u);

    // Phase 2: 50 000 ticks with the observer jammed (no signal, dt=0).
    // The orchestrator must not deadlock; every tick produces a frame.
    for (unsigned i = 0; i < 50000u; ++i) {
        push_jammed_sample();
        inner_api::inf_esc_core_inner_orchestrator_tick();
        const auto& f = inf_test::mock_apply_actuation::last_frame();
        INF_TEST_REQUIRE(frame_is_valid(f));
    }
    INF_TEST_REQUIRE_EQ(inf_test::mock_apply_actuation::call_count(),
                       frames_after_phase1 + 50000u);

    // Phase 3: explicit recovery — pipeline_init re-arms the lazy
    // startup gate and the orchestrator should be ready to accept a
    // healthy sample stream again.
    inf_esc_core_motor_pipeline_init();
    safety_api::init();
    for (unsigned i = 0; i < 10000u; ++i) {
        push_rotating_sample(t, kFeHz);
        inner_api::inf_esc_core_inner_orchestrator_tick();
        t += kDt;
        const auto& f = inf_test::mock_apply_actuation::last_frame();
        INF_TEST_REQUIRE(frame_is_valid(f));
    }
}

} // namespace

int main() {
    orchestrator_keeps_running_through_sensor_jam();
    INF_TEST_MAIN_RETURN();
}
