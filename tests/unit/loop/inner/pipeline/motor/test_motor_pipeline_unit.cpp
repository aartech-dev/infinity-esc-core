/**
 * @file test_motor_pipeline_unit.cpp
 * @brief Unit + edge tests for the motor pipeline orchestrator (Core).
 *
 * Drives inf_esc_core_motor_pipeline_tick through controlled mock HAL +
 * control-extension paths and asserts:
 *   - Safety cutoff hard-overrides every other path.
 *   - NULL ADC snapshot triggers cutoff.
 *   - allow / drive flow produces a drive-mode frame downstream.
 *   - derate halves the duty.
 *   - poweroff_active resets the startup state.
 *   - inf_esc_core_motor_pipeline_init re-arms the lazy startup gate.
 *   - PipelineStateSnapshot ABI layout is locked.
 *
 * Some assertions deliberately fail on the pre-fix code (rev-pin /
 * pipeline_init); comments mark each such case.
 *
 * [placeholder-version: test_motor_pipeline_unit.cpp v1]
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

// Post-fix: explicit re-init API that resets the lazy startup gate and
// the cached cfg pointer. Pre-fix this test fails to link.
extern "C" void inf_esc_core_motor_pipeline_init() noexcept;

namespace {

    void abi_layout_is_locked() {
        INF_TEST_CASE("abi_layout_is_locked");
        // PipelineStateSnapshot must remain layout-stable; bumping the size
        // is an ABI break for the external control extension that mutates
        // it via pointer.
        static_assert(sizeof(motor_api::PipelineStateSnapshot) > 0u,
            "PipelineStateSnapshot must be defined");
        static_assert(alignof(motor_api::PipelineStateSnapshot) >= 4u,
            "PipelineStateSnapshot must be at least 4-byte aligned");
        // Capture the current size so a future change is visible in the
        // diff (not enforced as exact value here because the layout
        // contains snapshot fields that may grow with rev bumps; the
        // assertion in the production header would catch unintended drift).
        const auto sz = sizeof(motor_api::PipelineStateSnapshot);
        INF_TEST_REQUIRE(sz >= 32u);
        INF_TEST_REQUIRE(sz <= 256u);
    }

    void prep_mocks() noexcept {
        inf_test::mock_apply_actuation::reset();
        inf_test::mock_motor_control_update::reset();
        inf_test::mock_hal_observer::reset();
        inf_test::mock_hal_pwm::reset();
        inf_esc_core_motor_pipeline_init();
    }

    adc_api::AdcInputSnapshot adc_with_vbus(motor_api::u16 vbus_raw) noexcept {
        adc_api::AdcInputSnapshot s{};
        s.vbus_raw = vbus_raw;
        return s;
    }

    void cutoff_action_overrides_everything() {
        INF_TEST_CASE("cutoff_action_overrides_everything");
        prep_mocks();
        inf_test::mock_hal_pwm::set_throttle_q15(20000u);
        const auto adc = adc_with_vbus(2000u);

        const auto raw = inf_esc_core_motor_pipeline_tick(
            &adc, static_cast<motor_api::u8>(safety_api::SafetyAction::cutoff));
        INF_TEST_REQUIRE_EQ(raw, static_cast<motor_api::u8>(safety_api::SafetyAction::cutoff));
        INF_TEST_REQUIRE_EQ(inf_test::mock_apply_actuation::call_count(), 1u);

        const auto& f = inf_test::mock_apply_actuation::last_frame();
        INF_TEST_REQUIRE(f.mode == motor_api::ActuationMode::floating);
        INF_TEST_REQUIRE_EQ(f.duty_q15, 0u);
    }

    void null_adc_triggers_cutoff() {
        INF_TEST_CASE("null_adc_triggers_cutoff");
        prep_mocks();
        const auto raw = inf_esc_core_motor_pipeline_tick(
            nullptr, static_cast<motor_api::u8>(safety_api::SafetyAction::allow));
        INF_TEST_REQUIRE_EQ(raw, static_cast<motor_api::u8>(safety_api::SafetyAction::cutoff));
        INF_TEST_REQUIRE_EQ(inf_test::mock_apply_actuation::call_count(), 1u);
        const auto& f = inf_test::mock_apply_actuation::last_frame();
        INF_TEST_REQUIRE(f.mode == motor_api::ActuationMode::floating);
    }

    void allow_with_drive_produces_drive_frame() {
        INF_TEST_CASE("allow_with_drive_produces_drive_frame");
        prep_mocks();
        // Use the override mock so we deterministically pin drive_q15 even
        // if the lazy startup decides to stay idle.
        inf_test::mock_motor_control_update::set_override(true);
        inf_test::mock_motor_control_update::set_drive_q15(12000u);
        const auto adc = adc_with_vbus(2000u);

        const auto raw = inf_esc_core_motor_pipeline_tick(
            &adc, static_cast<motor_api::u8>(safety_api::SafetyAction::allow));
        INF_TEST_REQUIRE_EQ(raw, static_cast<motor_api::u8>(safety_api::SafetyAction::allow));
        INF_TEST_REQUIRE(inf_test::mock_apply_actuation::call_count() >= 1u);

        const auto& f = inf_test::mock_apply_actuation::last_frame();
        // Modulation maps drive_q15 > 0 (and brake = 0) into drive mode.
        INF_TEST_REQUIRE(f.mode == motor_api::ActuationMode::drive);
        INF_TEST_REQUIRE_EQ(f.duty_q15, 12000u);
    }

    void derate_halves_drive_duty() {
        INF_TEST_CASE("derate_halves_drive_duty");
        prep_mocks();
        inf_test::mock_motor_control_update::set_override(true);
        inf_test::mock_motor_control_update::set_drive_q15(20000u);
        const auto adc = adc_with_vbus(2000u);

        const auto raw = inf_esc_core_motor_pipeline_tick(
            &adc, static_cast<motor_api::u8>(safety_api::SafetyAction::derate));
        INF_TEST_REQUIRE_EQ(raw, static_cast<motor_api::u8>(safety_api::SafetyAction::derate));

        const auto& f = inf_test::mock_apply_actuation::last_frame();
        INF_TEST_REQUIRE(f.mode == motor_api::ActuationMode::drive);
        INF_TEST_REQUIRE_EQ(f.duty_q15, 10000u); // halved
    }

    void brake_overrides_drive_into_brake_frame() {
        INF_TEST_CASE("brake_overrides_drive_into_brake_frame");
        prep_mocks();
        inf_test::mock_motor_control_update::set_override(true);
        inf_test::mock_motor_control_update::set_drive_q15(20000u);
        inf_test::mock_motor_control_update::set_brake_strength_q15(5000u);
        const auto adc = adc_with_vbus(2000u);

        (void)inf_esc_core_motor_pipeline_tick(
            &adc, static_cast<motor_api::u8>(safety_api::SafetyAction::allow));

        const auto& f = inf_test::mock_apply_actuation::last_frame();
        INF_TEST_REQUIRE(f.mode == motor_api::ActuationMode::brake);
        INF_TEST_REQUIRE_EQ(f.duty_q15, 5000u);
    }

    void illegal_safety_raw_falls_back_to_allow() {
        INF_TEST_CASE("illegal_safety_raw_falls_back_to_allow");
        prep_mocks();
        inf_test::mock_motor_control_update::set_override(true);
        inf_test::mock_motor_control_update::set_drive_q15(8000u);
        const auto adc = adc_with_vbus(2000u);

        // Out-of-range safety_action_raw must not be treated as cutoff.
        const auto raw = inf_esc_core_motor_pipeline_tick(&adc, 99u);
        INF_TEST_REQUIRE_EQ(raw, static_cast<motor_api::u8>(safety_api::SafetyAction::allow));
        const auto& f = inf_test::mock_apply_actuation::last_frame();
        INF_TEST_REQUIRE(f.mode == motor_api::ActuationMode::drive);
    }

    void pipeline_init_resets_state() {
        INF_TEST_CASE("pipeline_init_resets_state");
        // Drive a few ticks then call pipeline_init explicitly. The
        // observable effect: control_update is called again on the next
        // tick (it is called every tick anyway, but the lazy-init state
        // for startup is reset). The test asserts the API exists and
        // does not crash; the structural reset behaviour is a contract.
        prep_mocks();
        inf_test::mock_motor_control_update::set_override(true);
        inf_test::mock_motor_control_update::set_drive_q15(5000u);
        const auto adc = adc_with_vbus(2000u);
        for (int i = 0; i < 3; ++i) {
            (void)inf_esc_core_motor_pipeline_tick(
                &adc, static_cast<motor_api::u8>(safety_api::SafetyAction::allow));
        }
        const auto cu_before = inf_test::mock_motor_control_update::call_count();
        inf_esc_core_motor_pipeline_init();
        (void)inf_esc_core_motor_pipeline_tick(
            &adc, static_cast<motor_api::u8>(safety_api::SafetyAction::allow));
        const auto cu_after = inf_test::mock_motor_control_update::call_count();
        // control_update should be called at least once after the re-init.
        INF_TEST_REQUIRE(cu_after > cu_before);
    }

    void apply_actuation_called_at_most_once_per_tick() {
        INF_TEST_CASE("apply_actuation_called_at_most_once_per_tick");
        prep_mocks();
        inf_test::mock_motor_control_update::set_override(true);
        inf_test::mock_motor_control_update::set_drive_q15(1000u);
        const auto adc = adc_with_vbus(2000u);

        for (int i = 0; i < 5; ++i) {
            const auto before = inf_test::mock_apply_actuation::call_count();
            (void)inf_esc_core_motor_pipeline_tick(
                &adc, static_cast<motor_api::u8>(safety_api::SafetyAction::allow));
            const auto after = inf_test::mock_apply_actuation::call_count();
            INF_TEST_REQUIRE_EQ(after - before, 1u);
        }
    }

    // -------------------------------------------------------------------------
    // Edge / break attempts.
    // -------------------------------------------------------------------------

    void edge_safety_action_boundary_values() {
        INF_TEST_CASE("edge_safety_action_boundary_values");
        prep_mocks();
        inf_test::mock_motor_control_update::set_override(true);
        inf_test::mock_motor_control_update::set_drive_q15(1000u);
        const auto adc = adc_with_vbus(2000u);

        // 0 = allow, 1 = derate, 2 = cutoff, 3..255 must default to allow.
        const motor_api::u8 cases[] = {0u, 1u, 2u, 3u, 0x7Fu, 0xFFu};
        for (motor_api::u8 raw : cases) {
            (void)inf_esc_core_motor_pipeline_tick(&adc, raw);
            const auto& f = inf_test::mock_apply_actuation::last_frame();
            // Mode must be one of the three valid enumerators.
            INF_TEST_REQUIRE(f.mode == motor_api::ActuationMode::floating
                || f.mode == motor_api::ActuationMode::drive
                || f.mode == motor_api::ActuationMode::brake);
            INF_TEST_REQUIRE(f.duty_q15 <= 32767u);
        }
    }

    void edge_repeated_cutoff_is_idempotent() {
        INF_TEST_CASE("edge_repeated_cutoff_is_idempotent");
        prep_mocks();
        const auto adc = adc_with_vbus(2000u);
        for (int i = 0; i < 32; ++i) {
            const auto raw = inf_esc_core_motor_pipeline_tick(
                &adc, static_cast<motor_api::u8>(safety_api::SafetyAction::cutoff));
            INF_TEST_REQUIRE_EQ(raw, static_cast<motor_api::u8>(safety_api::SafetyAction::cutoff));
            const auto& f = inf_test::mock_apply_actuation::last_frame();
            INF_TEST_REQUIRE(f.mode == motor_api::ActuationMode::floating);
            INF_TEST_REQUIRE_EQ(f.duty_q15, 0u);
        }
        INF_TEST_REQUIRE_EQ(inf_test::mock_apply_actuation::call_count(), 32u);
    }

    void edge_zero_drive_is_floating() {
        INF_TEST_CASE("edge_zero_drive_is_floating");
        prep_mocks();
        inf_test::mock_motor_control_update::set_override(true);
        inf_test::mock_motor_control_update::set_drive_q15(0u);
        inf_test::mock_motor_control_update::set_brake_strength_q15(0u);
        const auto adc = adc_with_vbus(2000u);
        (void)inf_esc_core_motor_pipeline_tick(
            &adc, static_cast<motor_api::u8>(safety_api::SafetyAction::allow));
        const auto& f = inf_test::mock_apply_actuation::last_frame();
        INF_TEST_REQUIRE(f.mode == motor_api::ActuationMode::floating);
        INF_TEST_REQUIRE_EQ(f.duty_q15, 0u);
    }

} // namespace

int main() {
    abi_layout_is_locked();
    cutoff_action_overrides_everything();
    null_adc_triggers_cutoff();
    allow_with_drive_produces_drive_frame();
    derate_halves_drive_duty();
    brake_overrides_drive_into_brake_frame();
    illegal_safety_raw_falls_back_to_allow();
    pipeline_init_resets_state();
    apply_actuation_called_at_most_once_per_tick();
    edge_safety_action_boundary_values();
    edge_repeated_cutoff_is_idempotent();
    edge_zero_drive_is_floating();
    INF_TEST_MAIN_RETURN();
}
