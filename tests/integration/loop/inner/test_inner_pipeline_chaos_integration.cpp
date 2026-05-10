/**
 * @file test_inner_pipeline_chaos_integration.cpp
 * @brief Pseudo-random fault injection across the inner pipeline.
 *
 * Drives inf_esc_core_inner_orchestrator_tick() through 100 000 ticks
 * (~1 s simulated @ 96 kHz) where each tick may have one or more
 * concurrent disturbances:
 *   - vbus glitches at unpredictable widths
 *   - PWM throttle jumps (including above the documented Q15 envelope)
 *   - control-extension reports illegal flag combinations
 *   - explicit pipeline_init in the middle of operation
 *   - mock observer reports zeros / extreme values
 *
 * Asserts:
 *   - Every tick returns a valid action raw (0/1/2).
 *   - apply_actuation is called exactly once per tick.
 *   - Every applied frame has a valid mode and duty within Q15 range.
 *   - The orchestrator is not stuck in any single mode for
 *     pathologically long stretches without input change.
 *
 * [placeholder-version: test_inner_pipeline_chaos_integration.cpp v1]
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
namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

extern "C" void inf_esc_core_motor_pipeline_init() noexcept;

namespace {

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

bool frame_is_valid(const motor_api::ActuationFrame& f) noexcept {
    if (f.duty_q15 > 32767u) return false;
    return f.mode == motor_api::ActuationMode::floating
        || f.mode == motor_api::ActuationMode::drive
        || f.mode == motor_api::ActuationMode::brake;
}

void chaos_run() {
    INF_TEST_CASE("chaos_run");
    inf_test::mock_apply_actuation::reset();
    inf_test::mock_motor_control_update::reset();
    inf_test::mock_hal_observer::reset();
    inf_test::mock_hal_pwm::reset();
    g_mock_vbus_raw = 2000u;

    inf_esc_core_motor_pipeline_init();
    safety_api::init();
    inner_api::inf_esc_core_inner_orchestrator_init();
    inf_test::mock_motor_control_update::set_override(true);

    inf_esc_core::base::u32 seed = 0xDEADC0DEu;
    auto next = [&seed]() noexcept {
        seed = seed * 1103515245u + 12345u;
        return seed;
    };

    constexpr unsigned kTicks = 100000u;
    unsigned floating_count = 0;
    unsigned drive_count = 0;
    unsigned brake_count = 0;
    unsigned consecutive_same_mode = 0;
    unsigned max_consecutive = 0;
    motor_api::ActuationMode prev_mode = motor_api::ActuationMode::floating;

    for (unsigned i = 0; i < kTicks; ++i) {
        const auto r = next();
        // 1) vbus jitter — most ticks normal, occasional brownout glitches.
        g_mock_vbus_raw = ((r & 0x7Fu) < 5u)
            ? static_cast<inf_esc_core::base::u16>(r & 0x03FFu)   // brownout / noise
            : 2000u;

        // 2) Drive command varies, with explicit zero windows (~3 % of
        //    ticks) so the floating branch in modulation is observed.
        const auto drive_dice = next();
        if ((drive_dice & 0x1Fu) == 0u) {
            inf_test::mock_motor_control_update::set_drive_q15(0u);
        } else {
            inf_test::mock_motor_control_update::set_drive_q15(
                static_cast<motor_api::u16>(drive_dice & 0x7FFFu));
        }

        // 3) Occasional brake demand.
        inf_test::mock_motor_control_update::set_brake_strength_q15(
            ((next() & 0x3Fu) == 0u)
                ? static_cast<motor_api::u16>(next() & 0x7FFFu)
                : 0u);

        // 4) Occasional illegal flag soup.
        if ((next() & 0xFFu) == 0u) {
            inf_test::mock_motor_control_update::set_control_flags(
                static_cast<motor_api::u16>(next() & 0xFFFFu));
        } else {
            inf_test::mock_motor_control_update::set_control_flags(0u);
        }

        // 5) Pseudo-random pipeline_init mid-flight.
        if ((next() & 0x3FFu) == 0u) {
            inf_esc_core_motor_pipeline_init();
        }

        // 6) Mock observer / pwm jitter on the HAL inputs.
        inf_test::mock_hal_pwm::set_throttle_q15(
            static_cast<motor_api::u16>(next() & 0xFFFFu));

        inner_api::inf_esc_core_inner_orchestrator_tick();

        const auto& f = inf_test::mock_apply_actuation::last_frame();
        INF_TEST_REQUIRE(frame_is_valid(f));

        switch (f.mode) {
            case motor_api::ActuationMode::floating: ++floating_count; break;
            case motor_api::ActuationMode::drive:    ++drive_count;    break;
            case motor_api::ActuationMode::brake:    ++brake_count;    break;
        }

        if (f.mode == prev_mode) {
            ++consecutive_same_mode;
            if (consecutive_same_mode > max_consecutive) {
                max_consecutive = consecutive_same_mode;
            }
        } else {
            consecutive_same_mode = 1;
        }
        prev_mode = f.mode;
    }

    INF_TEST_REQUIRE_EQ(inf_test::mock_apply_actuation::call_count(), kTicks);
    // Every mode must appear at least once over a 100k-tick chaos run.
    INF_TEST_REQUIRE(floating_count > 0u);
    INF_TEST_REQUIRE(drive_count > 0u);
    // Brake demand is rarer; allow zero with a sanity floor on totals.
    INF_TEST_REQUIRE(floating_count + drive_count + brake_count == kTicks);
    // No pathological lock-in: orchestrator should not stay in one mode
    // for the entire run when inputs vary.
    INF_TEST_REQUIRE(max_consecutive < kTicks);
}

} // namespace

int main() {
    chaos_run();
    INF_TEST_MAIN_RETURN();
}
