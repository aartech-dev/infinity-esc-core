/**
 * @file test_modulation_pwm_unit.cpp
 * @brief Unit + edge tests for inf_esc_core_motor_modulation_step (Core).
 *
 * Covers the mode-priority decision table (brake > drive > floating),
 * the extension-clearing contract per mode, NULL-guards on the extern "C"
 * entry, and the rev_1 link-pin.
 *
 * The drive-mode extension behaviour depends on the build:
 *   - INF_ESC_TEST_MODULATION_EXTERNAL_EXTENSION undefined (default Core):
 *     drive mode CLEARS extension flags + payload.
 *   - INF_ESC_TEST_MODULATION_EXTERNAL_EXTENSION defined:
 *     drive mode PRESERVES extension flags + payload.
 *
 * Both variants are tested; the framework branches based on the macro.
 *
 * [placeholder-version: test_modulation_pwm_unit.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_modulation.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_pipeline_snapshots.hpp>
#include <support/inf_test_runner.hpp>

namespace mod = inf_esc_core::loop::inner::pipeline::motor::api::modulation;
namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

namespace {

    motor_api::PipelineStateSnapshot make_state(
            motor_api::u16 drive,
            motor_api::u16 brake) noexcept {
        motor_api::PipelineStateSnapshot st{};
        st.control.drive_q15 = drive;
        st.brake_strength_q15 = brake;
        return st;
    }

    // Pre-fill a frame with non-zero extension state so we can test that
    // the modulation step either clears or preserves it as required.
    motor_api::ActuationFrame seeded_frame() noexcept {
        motor_api::ActuationFrame f{};
        f.flags = motor_api::kActuationFlagBlendQ15Valid |
                  motor_api::kActuationFlagDutyAbcValid;
        f.blend_q15 = 0x1234;
        f.duty_abc.a_q15 = 1000;
        f.duty_abc.b_q15 = 2000;
        f.duty_abc.c_q15 = 3000;
        return f;
    }

    bool extension_is_clear(const motor_api::ActuationFrame& f) noexcept {
        return (f.flags & (motor_api::kActuationFlagBlendQ15Valid |
                           motor_api::kActuationFlagDutyAbcValid)) == 0u &&
               f.blend_q15 == 0 &&
               f.duty_abc.a_q15 == 0 &&
               f.duty_abc.b_q15 == 0 &&
               f.duty_abc.c_q15 == 0;
    }

    [[maybe_unused]] bool extension_is_preserved(const motor_api::ActuationFrame& f) noexcept {
        return (f.flags & motor_api::kActuationFlagBlendQ15Valid) != 0u &&
               (f.flags & motor_api::kActuationFlagDutyAbcValid) != 0u &&
               f.blend_q15 == 0x1234 &&
               f.duty_abc.a_q15 == 1000 &&
               f.duty_abc.b_q15 == 2000 &&
               f.duty_abc.c_q15 == 3000;
    }

    void floating_when_drive_and_brake_are_zero() {
        INF_TEST_CASE("floating_when_drive_and_brake_are_zero");
        const auto st = make_state(0, 0);
        auto f = seeded_frame();
        mod::inf_esc_core_motor_modulation_step(nullptr, &st, &f);
        INF_TEST_REQUIRE(f.mode == motor_api::ActuationMode::floating);
        INF_TEST_REQUIRE_EQ(f.duty_q15, 0u);
        // Floating ALWAYS clears extension regardless of build mode.
        INF_TEST_REQUIRE(extension_is_clear(f));
    }

    void drive_when_drive_positive_and_brake_zero() {
        INF_TEST_CASE("drive_when_drive_positive_and_brake_zero");
        const auto st = make_state(12345, 0);
        auto f = seeded_frame();
        mod::inf_esc_core_motor_modulation_step(nullptr, &st, &f);
        INF_TEST_REQUIRE(f.mode == motor_api::ActuationMode::drive);
        INF_TEST_REQUIRE_EQ(f.duty_q15, 12345u);

#if defined(INF_ESC_TEST_MODULATION_EXTERNAL_EXTENSION)
        // Build configured for an external commutation provider: drive
        // mode preserves the extension flags and payload set upstream.
        INF_TEST_REQUIRE(extension_is_preserved(f));
#else
        // Pure Core: drive mode must clear the extension to avoid feeding
        // stale per-phase values to apply_actuation.
        INF_TEST_REQUIRE(extension_is_clear(f));
#endif
    }

    void brake_overrides_drive() {
        INF_TEST_CASE("brake_overrides_drive");
        // Both drive AND brake set: brake must win (safety-first).
        const auto st = make_state(20000, 5000);
        auto f = seeded_frame();
        mod::inf_esc_core_motor_modulation_step(nullptr, &st, &f);
        INF_TEST_REQUIRE(f.mode == motor_api::ActuationMode::brake);
        INF_TEST_REQUIRE_EQ(f.duty_q15, 5000u);
        // Brake ALWAYS clears extension regardless of build mode.
        INF_TEST_REQUIRE(extension_is_clear(f));
    }

    void brake_when_only_brake_set() {
        INF_TEST_CASE("brake_when_only_brake_set");
        const auto st = make_state(0, 25000);
        auto f = seeded_frame();
        mod::inf_esc_core_motor_modulation_step(nullptr, &st, &f);
        INF_TEST_REQUIRE(f.mode == motor_api::ActuationMode::brake);
        INF_TEST_REQUIRE_EQ(f.duty_q15, 25000u);
        INF_TEST_REQUIRE(extension_is_clear(f));
    }

    void cfg_null_is_acceptable() {
        INF_TEST_CASE("cfg_null_is_acceptable");
        const auto st = make_state(1000, 0);
        auto f = seeded_frame();
        // cfg is unused by the current implementation; passing null must be
        // valid because the ABI documents it as reserved for future tuning.
        mod::inf_esc_core_motor_modulation_step(nullptr, &st, &f);
        INF_TEST_REQUIRE(f.mode == motor_api::ActuationMode::drive);
    }

    void null_state_or_frame_does_not_crash() {
        INF_TEST_CASE("null_state_or_frame_does_not_crash");
        motor_api::ActuationFrame f{};
        const auto st = make_state(0, 0);
        mod::inf_esc_core_motor_modulation_step(nullptr, nullptr, &f);
        mod::inf_esc_core_motor_modulation_step(nullptr, &st, nullptr);
        mod::inf_esc_core_motor_modulation_step(nullptr, nullptr, nullptr);
        INF_TEST_REQUIRE(true);
    }

    void rev_symbol_is_link_pinned() {
        INF_TEST_CASE("rev_symbol_is_link_pinned");
        mod::inf_esc_core_motor_modulation_api_rev_1();
        INF_TEST_REQUIRE(true);
    }

    // -------------------------------------------------------------------------
    // Edge / break attempts.
    // -------------------------------------------------------------------------

    void edge_max_q15_drive_and_brake_pass_through() {
        INF_TEST_CASE("edge_max_q15_drive_and_brake_pass_through");
        // Maximum Q15 values must round-trip into duty_q15. modulation_step
        // does not clamp — that is the snapshot producer's responsibility.
        {
            const auto st = make_state(32767, 0);
            auto f = seeded_frame();
            mod::inf_esc_core_motor_modulation_step(nullptr, &st, &f);
            INF_TEST_REQUIRE_EQ(f.duty_q15, 32767u);
        }
        {
            const auto st = make_state(0, 32767);
            auto f = seeded_frame();
            mod::inf_esc_core_motor_modulation_step(nullptr, &st, &f);
            INF_TEST_REQUIRE_EQ(f.duty_q15, 32767u);
        }
    }

    void edge_above_q15_passes_through_without_clamp() {
        INF_TEST_CASE("edge_above_q15_passes_through_without_clamp");
        // Values above Q15 max are passed through unchanged; documented
        // contract is that snapshot producers must clamp before publishing.
        const auto st = make_state(0xFFFFu, 0);
        auto f = seeded_frame();
        mod::inf_esc_core_motor_modulation_step(nullptr, &st, &f);
        INF_TEST_REQUIRE_EQ(f.duty_q15, 0xFFFFu);
    }

    void edge_repeat_calls_are_stateless() {
        INF_TEST_CASE("edge_repeat_calls_are_stateless");
        // No global state — calling the function many times in alternating
        // modes must produce mode N output for input N every time.
        motor_api::ActuationFrame f{};
        for (int i = 0; i < 100; ++i) {
            const auto st_drive = make_state(1000u + static_cast<motor_api::u16>(i), 0);
            mod::inf_esc_core_motor_modulation_step(nullptr, &st_drive, &f);
            INF_TEST_REQUIRE(f.mode == motor_api::ActuationMode::drive);

            const auto st_brake = make_state(0, 500u + static_cast<motor_api::u16>(i));
            mod::inf_esc_core_motor_modulation_step(nullptr, &st_brake, &f);
            INF_TEST_REQUIRE(f.mode == motor_api::ActuationMode::brake);

            const auto st_float = make_state(0, 0);
            mod::inf_esc_core_motor_modulation_step(nullptr, &st_float, &f);
            INF_TEST_REQUIRE(f.mode == motor_api::ActuationMode::floating);
        }
    }

    void edge_extension_only_cleared_in_brake_or_floating() {
        INF_TEST_CASE("edge_extension_only_cleared_in_brake_or_floating");
        // Brake/floating must clear the extension regardless of build flag.
        // This guards the safety contract: per-phase data must not survive
        // a transition into brake or floating mode under any configuration.
        {
            const auto st = make_state(0, 1u);
            auto f = seeded_frame();
            mod::inf_esc_core_motor_modulation_step(nullptr, &st, &f);
            INF_TEST_REQUIRE(extension_is_clear(f));
        }
        {
            const auto st = make_state(0, 0);
            auto f = seeded_frame();
            mod::inf_esc_core_motor_modulation_step(nullptr, &st, &f);
            INF_TEST_REQUIRE(extension_is_clear(f));
        }
    }

} // namespace

int main() {
    floating_when_drive_and_brake_are_zero();
    drive_when_drive_positive_and_brake_zero();
    brake_overrides_drive();
    brake_when_only_brake_set();
    cfg_null_is_acceptable();
    null_state_or_frame_does_not_crash();
    rev_symbol_is_link_pinned();
    edge_max_q15_drive_and_brake_pass_through();
    edge_above_q15_passes_through_without_clamp();
    edge_repeat_calls_are_stateless();
    edge_extension_only_cleared_in_brake_or_floating();
    INF_TEST_MAIN_RETURN();
}
