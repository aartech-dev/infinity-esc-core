/**
 * @file test_control_stub_unit.cpp
 * @brief Unit + edge tests for the Core motor control stub baseline.
 *
 * The stub is the default control TU when no external orchestrator is
 * selected. It also exposes per-field helper symbols so an external
 * orchestrator may use them as the baseline before overlaying enabled
 * features. Tests cover both the aggregate and per-field paths.
 *
 * [placeholder-version: test_control_stub_unit.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_pipeline_snapshots.hpp>
#include <support/inf_test_runner.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;
namespace cfg_api = inf_esc_core::loop::inner::pipeline::api;

extern "C" {
void inf_esc_core_motor_control_api_rev_1() noexcept;
void inf_esc_core_motor_control_default_torque_limit_q15(
    motor_api::PipelineStateSnapshot* state) noexcept;
void inf_esc_core_motor_control_default_brake_strength_q15(
    motor_api::PipelineStateSnapshot* state) noexcept;
void inf_esc_core_motor_control_default_drive_q15(
    motor_api::PipelineStateSnapshot* state) noexcept;
void inf_esc_core_motor_control_default_flags(
    motor_api::PipelineStateSnapshot* state) noexcept;
void inf_esc_core_motor_control_clear_extension(
    motor_api::PipelinePersistentState* rt) noexcept;
void inf_esc_core_motor_control_apply_defaults(
    motor_api::PipelineStateSnapshot* state,
    motor_api::PipelinePersistentState* rt) noexcept;
void inf_esc_core_motor_control_update(
    const motor_api::PipelineConfigSnapshot* cfg,
    motor_api::PipelinePersistentState* rt,
    motor_api::PipelineStateSnapshot* state) noexcept;
}

namespace {

void rev_1_link_pinned() {
    INF_TEST_CASE("rev_1_link_pinned");
    inf_esc_core_motor_control_api_rev_1();
    INF_TEST_REQUIRE(true);
}

void update_passes_command_into_drive() {
    INF_TEST_CASE("update_passes_command_into_drive");
    motor_api::PipelineStateSnapshot st{};
    motor_api::PipelinePersistentState rt{};
    st.input.command_q15 = 12345u;
    inf_esc_core_motor_control_update(nullptr, &rt, &st);
    INF_TEST_REQUIRE_EQ(st.control.drive_q15, 12345u);
    INF_TEST_REQUIRE_EQ(st.brake_strength_q15, 0u);
    INF_TEST_REQUIRE_EQ(st.torque_limit_q15, cfg_api::kMaxQ15);
    INF_TEST_REQUIRE_EQ(st.control.flags, 0u);
}

void update_clamps_drive_to_q15() {
    INF_TEST_CASE("update_clamps_drive_to_q15");
    motor_api::PipelineStateSnapshot st{};
    motor_api::PipelinePersistentState rt{};
    // Above-Q15 input must be clamped — defensive baseline.
    st.input.command_q15 = 0xFFFFu;
    inf_esc_core_motor_control_update(nullptr, &rt, &st);
    INF_TEST_REQUIRE_EQ(st.control.drive_q15, cfg_api::kMaxQ15);
}

void clear_extension_is_noop_when_schema_zero() {
    INF_TEST_CASE("clear_extension_is_noop_when_schema_zero");
    motor_api::PipelinePersistentState rt{};
    rt.control_extension_schema = 0u;
    // Pre-fill the extension words with a sentinel to detect any sneaky
    // wipe by the no-op path.
    for (cfg_api::u16 i = 0u; i < cfg_api::kMotorControlStateWordCapacity; ++i) {
        rt.control_extension_words[i] = 0xDEADBEEFu;
    }
    inf_esc_core_motor_control_clear_extension(&rt);
    INF_TEST_REQUIRE_EQ(rt.control_extension_schema, 0u);
    for (cfg_api::u16 i = 0u; i < cfg_api::kMotorControlStateWordCapacity; ++i) {
        INF_TEST_REQUIRE_EQ(rt.control_extension_words[i], 0xDEADBEEFu);
    }
}

void clear_extension_wipes_when_schema_nonzero() {
    INF_TEST_CASE("clear_extension_wipes_when_schema_nonzero");
    motor_api::PipelinePersistentState rt{};
    rt.control_extension_schema = 0x12345678u;
    for (cfg_api::u16 i = 0u; i < cfg_api::kMotorControlStateWordCapacity; ++i) {
        rt.control_extension_words[i] = 0xCAFEBABEu;
    }
    inf_esc_core_motor_control_clear_extension(&rt);
    INF_TEST_REQUIRE_EQ(rt.control_extension_schema, 0u);
    for (cfg_api::u16 i = 0u; i < cfg_api::kMotorControlStateWordCapacity; ++i) {
        INF_TEST_REQUIRE_EQ(rt.control_extension_words[i], 0u);
    }
}

void per_field_helpers_set_only_their_field() {
    INF_TEST_CASE("per_field_helpers_set_only_their_field");
    // The additive model relies on per-field helpers touching exactly one
    // output. Verify each helper does not clobber the other fields.
    motor_api::PipelineStateSnapshot st{};
    st.control.drive_q15 = 99u;
    st.brake_strength_q15 = 88u;
    st.torque_limit_q15 = 77u;
    st.control.flags = 0xABu;

    inf_esc_core_motor_control_default_torque_limit_q15(&st);
    INF_TEST_REQUIRE_EQ(st.torque_limit_q15, cfg_api::kMaxQ15);
    INF_TEST_REQUIRE_EQ(st.control.drive_q15, 99u);
    INF_TEST_REQUIRE_EQ(st.brake_strength_q15, 88u);
    INF_TEST_REQUIRE_EQ(st.control.flags, 0xABu);

    inf_esc_core_motor_control_default_brake_strength_q15(&st);
    INF_TEST_REQUIRE_EQ(st.brake_strength_q15, 0u);
    INF_TEST_REQUIRE_EQ(st.control.drive_q15, 99u);
    INF_TEST_REQUIRE_EQ(st.control.flags, 0xABu);

    inf_esc_core_motor_control_default_flags(&st);
    INF_TEST_REQUIRE_EQ(st.control.flags, 0u);
    INF_TEST_REQUIRE_EQ(st.control.drive_q15, 99u);

    st.input.command_q15 = 1234u;
    inf_esc_core_motor_control_default_drive_q15(&st);
    INF_TEST_REQUIRE_EQ(st.control.drive_q15, 1234u);
    INF_TEST_REQUIRE_EQ(st.brake_strength_q15, 0u);
    INF_TEST_REQUIRE_EQ(st.torque_limit_q15, cfg_api::kMaxQ15);
}

void null_state_or_rt_is_safe() {
    INF_TEST_CASE("null_state_or_rt_is_safe");
    inf_esc_core_motor_control_default_torque_limit_q15(nullptr);
    inf_esc_core_motor_control_default_brake_strength_q15(nullptr);
    inf_esc_core_motor_control_default_drive_q15(nullptr);
    inf_esc_core_motor_control_default_flags(nullptr);
    inf_esc_core_motor_control_clear_extension(nullptr);
    inf_esc_core_motor_control_apply_defaults(nullptr, nullptr);
    inf_esc_core_motor_control_update(nullptr, nullptr, nullptr);
    INF_TEST_REQUIRE(true);
}

void apply_defaults_matches_update() {
    INF_TEST_CASE("apply_defaults_matches_update");
    motor_api::PipelineStateSnapshot a{}, b{};
    motor_api::PipelinePersistentState ra{}, rb{};
    a.input.command_q15 = 5000u;
    b.input.command_q15 = 5000u;

    inf_esc_core_motor_control_apply_defaults(&a, &ra);
    inf_esc_core_motor_control_update(nullptr, &rb, &b);

    INF_TEST_REQUIRE_EQ(a.control.drive_q15, b.control.drive_q15);
    INF_TEST_REQUIRE_EQ(a.brake_strength_q15, b.brake_strength_q15);
    INF_TEST_REQUIRE_EQ(a.torque_limit_q15, b.torque_limit_q15);
    INF_TEST_REQUIRE_EQ(a.control.flags, b.control.flags);
}

} // namespace

int main() {
    rev_1_link_pinned();
    update_passes_command_into_drive();
    update_clamps_drive_to_q15();
    clear_extension_is_noop_when_schema_zero();
    clear_extension_wipes_when_schema_nonzero();
    per_field_helpers_set_only_their_field();
    null_state_or_rt_is_safe();
    apply_defaults_matches_update();
    INF_TEST_MAIN_RETURN();
}
