/**
 * @file test_input_pwm_unit.cpp
 * @brief Unit + edge tests for the PWM motor input backend (Core).
 *
 * PWM is the slot-racing input path. Tests assert:
 *   - The Core unified ABI delegates correctly to the platform PWM HAL.
 *   - Throttle and flag values round-trip from HAL to api_input::command_q15.
 *   - erpm_q16 is always 0 on this backend (PWM does not produce ERPM).
 *   - NULL / extreme values do not crash.
 *   - rev_2 link-pin works.
 *   - HAL rev_1 link-pin works (post B1-fix).
 *   - InputSnapshot ABI layout is locked.
 *
 * Built only when INF_ESC_CORE_INPUT_PROFILE=pwm.
 *
 * [placeholder-version: test_input_pwm_unit.cpp v2]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_input.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>
#include <support/inf_test_runner.hpp>
#include <support/mock_hal_pwm.hpp>

#if defined(INF_ESC_TEST_INPUT_PROFILE_PWM)

namespace api_input = inf_esc_core::loop::inner::pipeline::motor::api::input;
namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

// Forward-declare the HAL rev symbol so the test can verify the link-pin
// is satisfied. Pre-fix this would not compile (symbol does not exist).
extern "C" void inf_esc_core_hal_pwm_api_rev_1() noexcept;

namespace {

    void abi_layout_is_locked() {
        INF_TEST_CASE("abi_layout_is_locked");
        // InputSnapshot: u16 + u16 + u32 = 8 bytes, 4-byte aligned.
        INF_TEST_REQUIRE_EQ(sizeof(motor_api::InputSnapshot), 8u);
        INF_TEST_REQUIRE_EQ(alignof(motor_api::InputSnapshot), 4u);
    }

    void rev_2_symbol_is_link_pinned() {
        INF_TEST_CASE("rev_2_symbol_is_link_pinned");
        api_input::detail::inf_esc_core_motor_input_api_rev_2();
        INF_TEST_REQUIRE(true);
    }

    void hal_rev_1_symbol_is_link_pinned() {
        INF_TEST_CASE("hal_rev_1_symbol_is_link_pinned");
        // Post B1-fix: the platform PWM HAL declares rev_1, and the Core
        // backend init() pins it. Pre-fix this test would not link.
        inf_esc_core_hal_pwm_api_rev_1();
        INF_TEST_REQUIRE(true);
    }

    void init_calls_hal_init() {
        INF_TEST_CASE("init_calls_hal_init");
        inf_test::mock_hal_pwm::reset();
        api_input::init();
        INF_TEST_REQUIRE(inf_test::mock_hal_pwm::init_call_count() >= 1u);
    }

    void throttle_q15_round_trips_from_hal() {
        INF_TEST_CASE("throttle_q15_round_trips_from_hal");
        inf_test::mock_hal_pwm::reset();
        api_input::init();
        const motor_api::u16 cases[] = {0u, 1u, 100u, 12345u, 32767u};
        for (motor_api::u16 q : cases) {
            inf_test::mock_hal_pwm::set_throttle_q15(q);
            INF_TEST_REQUIRE_EQ(api_input::command_q15(), q);
        }
    }

    void flags_round_trip_from_hal() {
        INF_TEST_CASE("flags_round_trip_from_hal");
        inf_test::mock_hal_pwm::reset();
        api_input::init();
        const motor_api::u16 cases[] = {0u, 0x0001u, 0x00FFu, 0xFFFFu};
        for (motor_api::u16 f : cases) {
            inf_test::mock_hal_pwm::set_flags(f);
            INF_TEST_REQUIRE_EQ(api_input::flags(), f);
        }
    }

    void erpm_q16_is_zero_on_pwm() {
        INF_TEST_CASE("erpm_q16_is_zero_on_pwm");
        // PWM does not produce ERPM. The Core backend documents this as a
        // 0-return contract; downstream code reads ERPM from sensors.
        api_input::init();
        INF_TEST_REQUIRE_EQ(api_input::erpm_q16(), 0u);
    }

    void make_snapshot_packs_fields() {
        INF_TEST_CASE("make_snapshot_packs_fields");
        inf_test::mock_hal_pwm::reset();
        api_input::init();
        inf_test::mock_hal_pwm::set_throttle_q15(0x4321u);
        inf_test::mock_hal_pwm::set_flags(0x00ABu);

        motor_api::InputSnapshot snap{};
        snap.command_q15 = 0xDEAD; // pre-fill should be overwritten
        snap.flags = 0xBEEF;
        snap.erpm_q16 = 0xCAFEBABEu;
        api_input::make_snapshot(snap);

        INF_TEST_REQUIRE_EQ(snap.command_q15, 0x4321u);
        INF_TEST_REQUIRE_EQ(snap.flags, 0x00ABu);
        INF_TEST_REQUIRE_EQ(snap.erpm_q16, 0u);
    }

    // -------------------------------------------------------------------------
    // Edge / break attempts.
    // -------------------------------------------------------------------------

    void edge_repeat_init_idempotent() {
        INF_TEST_CASE("edge_repeat_init_idempotent");
        inf_test::mock_hal_pwm::reset();
        for (int i = 0; i < 16; ++i) {
            api_input::init();
        }
        // Init must propagate to HAL every time.
        INF_TEST_REQUIRE(inf_test::mock_hal_pwm::init_call_count() == 16u);
    }

    void edge_above_q15_clamps_to_max_q15() {
        INF_TEST_CASE("edge_above_q15_clamps_to_max_q15");
        // Producer contract is u16 [0..32767]. api_input::command_q15()
        // defensively saturates a buggy HAL value above the Q15 range to
        // 0x7FFF so the rest of the pipeline never sees an out-of-spec
        // command. Verify clamp at the u16 max and the just-over-max edge.
        inf_test::mock_hal_pwm::reset();
        api_input::init();
        const motor_api::u16 max_q15 = static_cast<motor_api::u16>(0x7FFFu);
        inf_test::mock_hal_pwm::set_throttle_q15(0xFFFFu);
        INF_TEST_REQUIRE_EQ(api_input::command_q15(), max_q15);
        inf_test::mock_hal_pwm::set_throttle_q15(0x8000u);
        INF_TEST_REQUIRE_EQ(api_input::command_q15(), max_q15);
        inf_test::mock_hal_pwm::set_throttle_q15(0x8001u);
        INF_TEST_REQUIRE_EQ(api_input::command_q15(), max_q15);
        // Boundary: exactly 0x7FFF is not clamped.
        inf_test::mock_hal_pwm::set_throttle_q15(max_q15);
        INF_TEST_REQUIRE_EQ(api_input::command_q15(), max_q15);
    }

    void edge_no_state_carryover_between_calls() {
        INF_TEST_CASE("edge_no_state_carryover_between_calls");
        // The PWM TU is a stateless delegate. Changing the HAL value must
        // be visible immediately; the previous read must not stick.
        inf_test::mock_hal_pwm::reset();
        api_input::init();
        inf_test::mock_hal_pwm::set_throttle_q15(1u);
        INF_TEST_REQUIRE_EQ(api_input::command_q15(), 1u);
        inf_test::mock_hal_pwm::set_throttle_q15(2u);
        INF_TEST_REQUIRE_EQ(api_input::command_q15(), 2u);
        inf_test::mock_hal_pwm::set_throttle_q15(0u);
        INF_TEST_REQUIRE_EQ(api_input::command_q15(), 0u);
    }

    void edge_make_snapshot_is_repeatable() {
        INF_TEST_CASE("edge_make_snapshot_is_repeatable");
        inf_test::mock_hal_pwm::reset();
        api_input::init();
        inf_test::mock_hal_pwm::set_throttle_q15(15000u);
        inf_test::mock_hal_pwm::set_flags(0x42u);
        motor_api::InputSnapshot a{};
        motor_api::InputSnapshot b{};
        api_input::make_snapshot(a);
        api_input::make_snapshot(b);
        INF_TEST_REQUIRE_EQ(a.command_q15, b.command_q15);
        INF_TEST_REQUIRE_EQ(a.flags, b.flags);
        INF_TEST_REQUIRE_EQ(a.erpm_q16, b.erpm_q16);
    }

    void edge_burst_no_drift() {
        INF_TEST_CASE("edge_burst_no_drift");
        inf_test::mock_hal_pwm::reset();
        api_input::init();
        inf_test::mock_hal_pwm::set_throttle_q15(20000u);
        inf_test::mock_hal_pwm::set_flags(0x07u);
        for (int i = 0; i < 10000; ++i) {
            INF_TEST_REQUIRE_EQ(api_input::command_q15(), 20000u);
            INF_TEST_REQUIRE_EQ(api_input::flags(), 0x07u);
        }
    }

} // namespace

int main() {
    abi_layout_is_locked();
    rev_2_symbol_is_link_pinned();
    hal_rev_1_symbol_is_link_pinned();
    init_calls_hal_init();
    throttle_q15_round_trips_from_hal();
    flags_round_trip_from_hal();
    erpm_q16_is_zero_on_pwm();
    make_snapshot_packs_fields();
    edge_repeat_init_idempotent();
    edge_above_q15_clamps_to_max_q15();
    edge_no_state_carryover_between_calls();
    edge_make_snapshot_is_repeatable();
    edge_burst_no_drift();
    INF_TEST_MAIN_RETURN();
}

#else

int main() {
    return 0;
}

#endif
