/**
 * @file test_input_analog_throttle_unit.cpp
 * @brief Unit + edge tests for the analog-throttle motor input backend (Core).
 *
 * Analog throttle is the slot-racing input path defined by ADR 0008
 * (Remora throttle is analog on PA6, sampled by ADC). This file is the
 * Core-side companion to test_input_pwm_unit.cpp, exercising the
 * same ABI surface against the analog backend.
 *
 * Asserts:
 *   - The Core unified ABI delegates correctly to the platform
 *     analog-throttle HAL.
 *   - Throttle and flag values round-trip from HAL to
 *     api_input::command_q15.
 *   - erpm_q16 is always 0 on this backend (analog throttle does not
 *     produce ERPM).
 *   - NULL / extreme values do not crash.
 *   - rev_2 link-pin works.
 *   - HAL rev_1 link-pin works (mirrors input_pwm fix).
 *   - InputSnapshot ABI layout is locked.
 *
 * Built only when INF_ESC_CORE_INPUT_PROFILE=analog (the cmake test
 * driver defines INF_ESC_TEST_INPUT_PROFILE_ANALOG=1 in that case).
 *
 * [placeholder-version: test_input_analog_throttle_unit.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_input.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>
#include <support/inf_test_runner.hpp>
#include <support/mock_hal_analog_throttle.hpp>

#if defined(INF_ESC_TEST_INPUT_PROFILE_ANALOG)

namespace api_input = inf_esc_core::loop::inner::pipeline::motor::api::input;
namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

// Forward-declare the HAL rev symbol so the test can verify the link-pin
// is satisfied. Pre-fix this would not compile (symbol does not exist).
extern "C" void inf_esc_core_hal_analog_throttle_api_rev_1() noexcept;

namespace {

    void abi_layout_is_locked() {
        INF_TEST_CASE("abi_layout_is_locked");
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
        // The platform analog-throttle HAL declares rev_1, and the Core
        // backend init() pins it. Without this contract a stale board
        // layer would not fail to link.
        inf_esc_core_hal_analog_throttle_api_rev_1();
        INF_TEST_REQUIRE(true);
    }

    void init_calls_hal_init() {
        INF_TEST_CASE("init_calls_hal_init");
        // The 2026-05-21 motor bring-up audit found a Performance
        // failure mode where the backend's init never primed the HAL;
        // this counter would have caught it.
        inf_test::mock_hal_analog_throttle::reset();
        api_input::init();
        INF_TEST_REQUIRE(inf_test::mock_hal_analog_throttle::init_call_count() >= 1u);
    }

    void throttle_q15_round_trips_from_hal() {
        INF_TEST_CASE("throttle_q15_round_trips_from_hal");
        // The actual Performance bug: throttle_q15() returned a value
        // that never reached the unified motor input ABI because the
        // backend was reading a never-published latch. Round-trip
        // every interesting value to confirm the wiring is clean.
        inf_test::mock_hal_analog_throttle::reset();
        api_input::init();
        const motor_api::u16 cases[] = {0u, 1u, 100u, 12345u, 32767u};
        for (motor_api::u16 q : cases) {
            inf_test::mock_hal_analog_throttle::set_throttle_q15(q);
            INF_TEST_REQUIRE_EQ(api_input::command_q15(), q);
        }
    }

    void each_read_pulls_from_hal() {
        INF_TEST_CASE("each_read_pulls_from_hal");
        // Consumer-pulled ADC: every call into command_q15() must
        // actually hit the HAL accessor (no caching). The read counter
        // catches a bridge that latches the first sample and returns
        // it forever — that would have been the "throttle stuck at
        // first ADC reading" failure mode.
        inf_test::mock_hal_analog_throttle::reset();
        api_input::init();
        const auto reads_after_init =
            inf_test::mock_hal_analog_throttle::throttle_read_count();
        constexpr int kCalls = 8;
        for (int i = 0; i < kCalls; ++i) {
            (void)api_input::command_q15();
        }
        const auto reads_after_calls =
            inf_test::mock_hal_analog_throttle::throttle_read_count();
        INF_TEST_REQUIRE_EQ(reads_after_calls - reads_after_init,
                            static_cast<inf_esc_core::base::u32>(kCalls));
    }

    void flags_round_trip_from_hal() {
        INF_TEST_CASE("flags_round_trip_from_hal");
        inf_test::mock_hal_analog_throttle::reset();
        api_input::init();
        const motor_api::u16 cases[] = {0u, 0x0001u, 0x00FFu, 0xFFFFu};
        for (motor_api::u16 f : cases) {
            inf_test::mock_hal_analog_throttle::set_flags(f);
            INF_TEST_REQUIRE_EQ(api_input::flags(), f);
        }
    }

    void erpm_q16_is_zero_on_analog() {
        INF_TEST_CASE("erpm_q16_is_zero_on_analog");
        // Analog throttle does not produce ERPM (no edges to time);
        // downstream code reads ERPM from sensors.
        api_input::init();
        INF_TEST_REQUIRE_EQ(api_input::erpm_q16(), 0u);
    }

    void make_snapshot_packs_fields() {
        INF_TEST_CASE("make_snapshot_packs_fields");
        inf_test::mock_hal_analog_throttle::reset();
        api_input::init();
        inf_test::mock_hal_analog_throttle::set_throttle_q15(0x4321u);
        inf_test::mock_hal_analog_throttle::set_flags(0x00ABu);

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
        inf_test::mock_hal_analog_throttle::reset();
        for (int i = 0; i < 16; ++i) {
            api_input::init();
        }
        INF_TEST_REQUIRE_EQ(inf_test::mock_hal_analog_throttle::init_call_count(), 16u);
    }

    void edge_above_q15_clamps_to_max_q15() {
        INF_TEST_CASE("edge_above_q15_clamps_to_max_q15");
        // Producer contract is u16 [0..32767]. api_input::command_q15()
        // defensively saturates a buggy HAL value above the Q15 range
        // to 0x7FFF so the rest of the pipeline never sees an
        // out-of-spec command.
        inf_test::mock_hal_analog_throttle::reset();
        api_input::init();
        const motor_api::u16 max_q15 = static_cast<motor_api::u16>(0x7FFFu);
        inf_test::mock_hal_analog_throttle::set_throttle_q15(0xFFFFu);
        INF_TEST_REQUIRE_EQ(api_input::command_q15(), max_q15);
        inf_test::mock_hal_analog_throttle::set_throttle_q15(0x8000u);
        INF_TEST_REQUIRE_EQ(api_input::command_q15(), max_q15);
        inf_test::mock_hal_analog_throttle::set_throttle_q15(0x8001u);
        INF_TEST_REQUIRE_EQ(api_input::command_q15(), max_q15);
        inf_test::mock_hal_analog_throttle::set_throttle_q15(max_q15);
        INF_TEST_REQUIRE_EQ(api_input::command_q15(), max_q15);
    }

    void edge_no_state_carryover_between_calls() {
        INF_TEST_CASE("edge_no_state_carryover_between_calls");
        // The analog-throttle TU is a stateless delegate. Changing the
        // HAL value must be visible immediately; the previous read
        // must not stick.
        inf_test::mock_hal_analog_throttle::reset();
        api_input::init();
        inf_test::mock_hal_analog_throttle::set_throttle_q15(100u);
        INF_TEST_REQUIRE_EQ(api_input::command_q15(), 100u);
        inf_test::mock_hal_analog_throttle::set_throttle_q15(200u);
        INF_TEST_REQUIRE_EQ(api_input::command_q15(), 200u);
        inf_test::mock_hal_analog_throttle::set_throttle_q15(0u);
        INF_TEST_REQUIRE_EQ(api_input::command_q15(), 0u);
    }

    void edge_below_min_flag_propagates() {
        INF_TEST_CASE("edge_below_min_flag_propagates");
        // The platform layer raises bit 0 (below_min) when the ADC raw
        // value is below analog_min; the bridge must forward that
        // verbatim so downstream code can apply its own deadband
        // policy.
        constexpr motor_api::u16 kBelowMin = 1u << 0;
        inf_test::mock_hal_analog_throttle::reset();
        api_input::init();
        inf_test::mock_hal_analog_throttle::set_throttle_q15(0u);
        inf_test::mock_hal_analog_throttle::set_flags(kBelowMin);
        INF_TEST_REQUIRE_EQ(api_input::flags(), kBelowMin);
        INF_TEST_REQUIRE_EQ(api_input::command_q15(), 0u);
    }

    void edge_above_max_flag_propagates() {
        INF_TEST_CASE("edge_above_max_flag_propagates");
        constexpr motor_api::u16 kAboveMax = 1u << 1;
        inf_test::mock_hal_analog_throttle::reset();
        api_input::init();
        inf_test::mock_hal_analog_throttle::set_throttle_q15(0x7FFFu);
        inf_test::mock_hal_analog_throttle::set_flags(kAboveMax);
        INF_TEST_REQUIRE_EQ(api_input::flags(), kAboveMax);
        INF_TEST_REQUIRE_EQ(api_input::command_q15(), 0x7FFFu);
    }

}  // namespace

int main() {
    abi_layout_is_locked();
    rev_2_symbol_is_link_pinned();
    hal_rev_1_symbol_is_link_pinned();
    init_calls_hal_init();
    throttle_q15_round_trips_from_hal();
    each_read_pulls_from_hal();
    flags_round_trip_from_hal();
    erpm_q16_is_zero_on_analog();
    make_snapshot_packs_fields();
    edge_repeat_init_idempotent();
    edge_above_q15_clamps_to_max_q15();
    edge_no_state_carryover_between_calls();
    edge_below_min_flag_propagates();
    edge_above_max_flag_propagates();
    INF_TEST_MAIN_RETURN();
}

#else  // !INF_ESC_TEST_INPUT_PROFILE_ANALOG

int main() {
    // This file is gated on INF_ESC_CORE_INPUT_PROFILE=analog. Other
    // backends compile a trivial main so the test target still links.
    return 0;
}

#endif  // INF_ESC_TEST_INPUT_PROFILE_ANALOG
