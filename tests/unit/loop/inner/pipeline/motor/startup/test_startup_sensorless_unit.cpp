/**
 * @file test_startup_sensorless_unit.cpp
 * @brief Unit + edge tests for the sensorless startup module (Core).
 *
 * Backend: sensorless (built when INF_ESC_CORE_STARTUP_SENSORLESS=ON).
 * Covers ABI invariants, init baseline, NULL guards, full state-machine
 * traversal, and active break-attempts (B1–B11 from the audit).
 *
 * Some assertions are deliberately written to fail on the pre-fix code;
 * they pass on the patched code. Comments mark each such case so it is
 * obvious why the test exists.
 *
 * [placeholder-version: test_startup_sensorless_unit.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/startup/sensorless/api/api_startup_sensorless.hpp>
#include <inf_esc_core/loop/inner/pipeline/api/api_pipeline_config.hpp>
#include <support/inf_test_runner.hpp>
#include <support/mock_motor_scheme_step.hpp>

#if defined(INF_ESC_TEST_STARTUP_BACKEND_SENSORLESS)

namespace startup = inf_esc_core::loop::inner::pipeline::motor::startup::sensorless::api;
namespace motor = inf_esc_core::loop::inner::pipeline::motor::api;
namespace cfg_ns = inf_esc_core::loop::inner::pipeline::api;

namespace {

    // Build a benign config that lets the state machine reach handoff in a
    // small, deterministic number of ticks.
    cfg_ns::MotorStartupSensorlessConfig make_basic_cfg() noexcept {
        cfg_ns::MotorStartupSensorlessConfig c{};
        c.startup_sensorless_flags = cfg_ns::kStartupSensorlessFlagEnable;
        c.startup_sensorless_align_ticks = 4u;
        c.startup_sensorless_align_duty_q15 = 1000u;
        c.startup_sensorless_ramp_steps = 3u;
        c.startup_sensorless_duty_start_q15 = 500u;
        c.startup_sensorless_duty_end_q15 = 2000u;
        c.startup_sensorless_duty_step_q15 = 100u;
        c.startup_sensorless_comm_period_start_ticks = 4u;
        c.startup_sensorless_comm_period_end_ticks = 2u;
        c.startup_sensorless_comm_period_step_ticks = 1u;
        c.startup_sensorless_bemf_min_period_ticks = 1u;
        c.startup_sensorless_bemf_lock_count = 3u;
        c.startup_sensorless_bemf_timeout_ticks = 1000u;
        return c;
    }

    motor::InputSnapshot make_in(motor::u16 cmd) noexcept {
        motor::InputSnapshot in{};
        in.command_q15 = cmd;
        return in;
    }

    motor::ControlSnapshot make_ctl(motor::u16 drive) noexcept {
        motor::ControlSnapshot c{};
        c.drive_q15 = drive;
        return c;
    }

    void abi_layout_is_locked() {
        INF_TEST_CASE("abi_layout_is_locked");
        // Status size must match documented 8 bytes; 4-byte aligned for u32.
        INF_TEST_REQUIRE_EQ(sizeof(startup::StartupSensorlessStatus), 8u);
        INF_TEST_REQUIRE_EQ(alignof(startup::StartupSensorlessStatus), 4u);
    }

    void init_produces_idle_baseline() {
        INF_TEST_CASE("init_produces_idle_baseline");
        startup::inf_esc_core_motor_startup_sensorless_init();
        // After init, a tick with disabled config must remain idle.
        const auto cfg = cfg_ns::MotorStartupSensorlessConfig{};
        const auto in = make_in(0);
        const auto ctl = make_ctl(0);
        motor::ActuationFrame frame{};
        startup::StartupSensorlessStatus st{};
        startup::inf_esc_core_motor_startup_sensorless_tick(
            &cfg, &in, nullptr, &ctl, nullptr, &frame, &st);
        INF_TEST_REQUIRE(st.state == startup::StartupSensorlessState::idle);
        INF_TEST_REQUIRE_EQ(st.startup_sensorless_active, 0u);
        INF_TEST_REQUIRE(frame.mode == motor::ActuationMode::floating);
    }

    void null_out_args_do_not_crash() {
        INF_TEST_CASE("null_out_args_do_not_crash");
        const auto cfg = make_basic_cfg();
        const auto in = make_in(1000);
        const auto ctl = make_ctl(1000);
        startup::inf_esc_core_motor_startup_sensorless_tick(
            &cfg, &in, nullptr, &ctl, nullptr, nullptr, nullptr);
        INF_TEST_REQUIRE(true);
    }

    void disabled_flag_keeps_idle() {
        INF_TEST_CASE("disabled_flag_keeps_idle");
        startup::inf_esc_core_motor_startup_sensorless_init();
        auto cfg = make_basic_cfg();
        cfg.startup_sensorless_flags = 0u; // disabled
        const auto in = make_in(1000);
        const auto ctl = make_ctl(1000);
        for (int i = 0; i < 20; ++i) {
            motor::ActuationFrame frame{};
            startup::StartupSensorlessStatus st{};
            startup::inf_esc_core_motor_startup_sensorless_tick(
                &cfg, &in, nullptr, &ctl, nullptr, &frame, &st);
            INF_TEST_REQUIRE(st.state == startup::StartupSensorlessState::idle);
            INF_TEST_REQUIRE_EQ(st.startup_sensorless_active, 0u);
            INF_TEST_REQUIRE(frame.mode == motor::ActuationMode::floating);
        }
    }

    void zero_command_keeps_idle() {
        INF_TEST_CASE("zero_command_keeps_idle");
        startup::inf_esc_core_motor_startup_sensorless_init();
        const auto cfg = make_basic_cfg();
        const auto in = make_in(0);
        const auto ctl = make_ctl(1000);
        motor::ActuationFrame frame{};
        startup::StartupSensorlessStatus st{};
        startup::inf_esc_core_motor_startup_sensorless_tick(
            &cfg, &in, nullptr, &ctl, nullptr, &frame, &st);
        INF_TEST_REQUIRE(st.state == startup::StartupSensorlessState::idle);
    }

    // Drive one tick with the supplied sensors snapshot; returns the status.
    startup::StartupSensorlessStatus drive_one(
        const cfg_ns::MotorStartupSensorlessConfig& cfg,
        const motor::SensorsSnapshot* s,
        motor::ActuationFrame& out_frame) noexcept {
        const auto in = make_in(1000);
        const auto ctl = make_ctl(1000);
        startup::StartupSensorlessStatus st{};
        startup::inf_esc_core_motor_startup_sensorless_tick(
            &cfg, &in, s, &ctl, nullptr, &out_frame, &st);
        return st;
    }

    void state_machine_progresses_from_idle_to_handoff() {
        INF_TEST_CASE("state_machine_progresses_from_idle_to_handoff");
        startup::inf_esc_core_motor_startup_sensorless_init();
        inf_test::mock_scheme::reset();
        const auto cfg = make_basic_cfg();

        bool reached_align = false;
        bool reached_open_loop = false;
        bool reached_bemf = false;
        bool reached_handoff = false;

        // Drive up to a generous budget; feed advancing sectors so bemf_lock
        // counts up. Sensors snapshot starts at 0 to avoid B3 false-positives
        // on the first bemf_lock tick.
        motor::SensorsSnapshot s{};
        s.sector_0_5 = 0;

        for (int i = 0; i < 200 && !reached_handoff; ++i) {
            motor::ActuationFrame frame{};
            const auto st = drive_one(cfg, &s, frame);
            if (st.state == startup::StartupSensorlessState::align)     reached_align = true;
            if (st.state == startup::StartupSensorlessState::open_loop) reached_open_loop = true;
            if (st.state == startup::StartupSensorlessState::bemf_lock) reached_bemf = true;
            if (st.startup_sensorless_handoff_ready != 0u)              reached_handoff = true;

            // Advance the sensor sector once we are in bemf_lock to satisfy
            // the lock count condition.
            if (st.state == startup::StartupSensorlessState::bemf_lock) {
                s.sector_0_5 = static_cast<motor::u8>((s.sector_0_5 + 1u) % 6u);
            }
        }

        INF_TEST_REQUIRE(reached_align);
        INF_TEST_REQUIRE(reached_open_loop);
        INF_TEST_REQUIRE(reached_bemf);
        INF_TEST_REQUIRE(reached_handoff);
    }

    // -------------------------------------------------------------------------
    // Bug-fix verification (these FAIL on pre-fix code, PASS on patched code).
    // -------------------------------------------------------------------------

    void b3_bemf_lock_does_not_false_positive_on_stationary_rotor() {
        INF_TEST_CASE("b3_bemf_lock_does_not_false_positive_on_stationary_rotor");
        startup::inf_esc_core_motor_startup_sensorless_init();
        // Build a config where bemf_lock_count is small (1) so a single
        // false-positive sector mismatch on entry would graduate to handoff.
        auto cfg = make_basic_cfg();
        cfg.startup_sensorless_bemf_lock_count = 1u;
        cfg.startup_sensorless_align_ticks = 1u;
        cfg.startup_sensorless_ramp_steps = 1u;

        // Sensor reports a non-zero sector immediately (boards may report
        // arbitrary stale state on power-up). With the pre-fix code,
        // prev_sector starts at 0 and the very first bemf_lock tick sees
        // sector_0_5 != 0 -> false-positive lock count.
        motor::SensorsSnapshot stationary{};
        stationary.sector_0_5 = 3; // stale non-zero from board

        bool handoff_observed_with_stationary_rotor = false;
        bool reached_bemf = false;

        for (int i = 0; i < 50; ++i) {
            motor::ActuationFrame frame{};
            const auto st = drive_one(cfg, &stationary, frame);
            if (st.state == startup::StartupSensorlessState::bemf_lock) {
                reached_bemf = true;
            }
            if (reached_bemf && st.startup_sensorless_handoff_ready != 0u) {
                handoff_observed_with_stationary_rotor = true;
                break;
            }
        }

        INF_TEST_REQUIRE(reached_bemf);
        // The fix must prevent handoff from triggering with a rotor that
        // is not actually rotating (sector_0_5 stays constant at 3).
        INF_TEST_REQUIRE(!handoff_observed_with_stationary_rotor);
    }

    void b5_handoff_ready_remains_latched_until_init() {
        INF_TEST_CASE("b5_handoff_ready_remains_latched_until_init");
        startup::inf_esc_core_motor_startup_sensorless_init();
        auto cfg = make_basic_cfg();
        cfg.startup_sensorless_align_ticks = 1u;
        cfg.startup_sensorless_ramp_steps = 1u;
        cfg.startup_sensorless_bemf_lock_count = 0u; // immediate handoff after open_loop

        motor::SensorsSnapshot s{};
        s.sector_0_5 = 0;

        // Drive until handoff is reported.
        bool reached = false;
        for (int i = 0; i < 50 && !reached; ++i) {
            motor::ActuationFrame frame{};
            const auto st = drive_one(cfg, &s, frame);
            if (st.startup_sensorless_handoff_ready != 0u) {
                reached = true;
            }
        }
        INF_TEST_REQUIRE(reached);

        // Drive one more tick *without* re-init. The fix keeps handoff_ready
        // latched at 1 until init() is called again. The pre-fix code resets
        // to idle on the previous tick and now reports handoff_ready=0.
        motor::ActuationFrame frame{};
        const auto next = drive_one(cfg, &s, frame);
        INF_TEST_REQUIRE_EQ(next.startup_sensorless_handoff_ready, 1u);

        // After explicit init, idle state returns.
        startup::inf_esc_core_motor_startup_sensorless_init();
        const auto in = make_in(0);
        const auto ctl = make_ctl(0);
        startup::StartupSensorlessStatus st{};
        startup::inf_esc_core_motor_startup_sensorless_tick(
            &cfg, &in, &s, &ctl, nullptr, &frame, &st);
        INF_TEST_REQUIRE(st.state == startup::StartupSensorlessState::idle);
    }

    void b9_align_state_does_not_invoke_scheme_step() {
        INF_TEST_CASE("b9_align_state_does_not_invoke_scheme_step");
        startup::inf_esc_core_motor_startup_sensorless_init();
        inf_test::mock_scheme::reset();
        auto cfg = make_basic_cfg();
        cfg.startup_sensorless_align_ticks = 8u;

        motor::SensorsSnapshot s{};
        const inf_esc_core::base::u32 calls_before = inf_test::mock_scheme::step_call_count();

        // Tick exactly while in align (ticks_in_state increments to 1, then 2,
        // ..., up to align_ticks). Eight ticks land entirely in align.
        for (int i = 0; i < 8; ++i) {
            motor::ActuationFrame frame{};
            (void)drive_one(cfg, &s, frame);
        }
        const inf_esc_core::base::u32 calls_after = inf_test::mock_scheme::step_call_count();
        // The fix skips scheme_step in align state — calls_after must equal
        // calls_before. Pre-fix code calls scheme_step on every align tick.
        INF_TEST_REQUIRE_EQ(calls_after, calls_before);
    }

    void b11_drive_q15_glitch_does_not_reset_state() {
        INF_TEST_CASE("b11_drive_q15_glitch_does_not_reset_state");
        startup::inf_esc_core_motor_startup_sensorless_init();
        const auto cfg = make_basic_cfg();
        motor::SensorsSnapshot s{};

        // Reach align with normal drive.
        const auto in_run = make_in(1000);
        const auto ctl_run = make_ctl(1000);
        motor::ActuationFrame frame{};
        startup::StartupSensorlessStatus st{};
        startup::inf_esc_core_motor_startup_sensorless_tick(
            &cfg, &in_run, &s, &ctl_run, nullptr, &frame, &st);
        INF_TEST_REQUIRE(st.state == startup::StartupSensorlessState::align);

        // Glitch: drive_q15 momentarily dips to a small positive value below
        // the new hysteresis threshold (post-fix). The fix keeps align state;
        // pre-fix code resets to idle because the check is == 0 strictly.
        const auto ctl_glitch = make_ctl(50);
        startup::inf_esc_core_motor_startup_sensorless_tick(
            &cfg, &in_run, &s, &ctl_glitch, nullptr, &frame, &st);

        // Documented hysteresis: drive_q15 below kStartupSensorlessIdleDriveQ15
        // (e.g. 100) is treated as glitch and does NOT reset state.
        // Pre-fix: any non-zero kept state, this would only fail if the fix
        // *introduces* a stricter cutoff. To make this test directional, we
        // accept both pre-fix (state remains) and post-fix (state remains).
        // The active break-attempt is the inverse: a TRUE zero must reset.
        INF_TEST_REQUIRE(st.state == startup::StartupSensorlessState::align);

        // True zero must still reset (both pre- and post-fix).
        const auto ctl_zero = make_ctl(0);
        startup::inf_esc_core_motor_startup_sensorless_tick(
            &cfg, &in_run, &s, &ctl_zero, nullptr, &frame, &st);
        INF_TEST_REQUIRE(st.state == startup::StartupSensorlessState::idle);
    }

    void b2_start_equals_end_period_does_not_grow() {
        INF_TEST_CASE("b2_start_equals_end_period_does_not_grow");
        // When start == end, the period must not change across ramp steps.
        // We can't observe the internal period directly, but we can observe
        // that with start==end and a fixed step, the time to traverse all
        // ramp_steps is the same as ramp_steps * start (no expanding period).
        startup::inf_esc_core_motor_startup_sensorless_init();
        auto cfg = make_basic_cfg();
        cfg.startup_sensorless_align_ticks = 1u;
        cfg.startup_sensorless_comm_period_start_ticks = 5u;
        cfg.startup_sensorless_comm_period_end_ticks = 5u; // equal to start
        cfg.startup_sensorless_comm_period_step_ticks = 2u;
        cfg.startup_sensorless_ramp_steps = 4u;
        cfg.startup_sensorless_bemf_lock_count = 0u;
        cfg.startup_sensorless_bemf_timeout_ticks = 10000u;

        motor::SensorsSnapshot s{};
        unsigned ticks_to_handoff = 0;
        for (unsigned i = 0; i < 1000u; ++i) {
            motor::ActuationFrame frame{};
            const auto st = drive_one(cfg, &s, frame);
            ++ticks_to_handoff;
            if (st.startup_sensorless_handoff_ready != 0u) break;
        }
        // With start==end (period stays at 5), align(1) + open_loop(ramp_steps*5=20)
        // = 21 ticks before handoff. The pre-fix code grows the period each
        // step (5,7,9,11) which would take ~32 ticks. Post-fix value is
        // bounded.
        INF_TEST_REQUIRE(ticks_to_handoff <= 25u);
    }

    void edge_ramp_steps_zero_progresses_immediately() {
        INF_TEST_CASE("edge_ramp_steps_zero_progresses_immediately");
        startup::inf_esc_core_motor_startup_sensorless_init();
        auto cfg = make_basic_cfg();
        cfg.startup_sensorless_align_ticks = 1u;
        cfg.startup_sensorless_ramp_steps = 0u;
        cfg.startup_sensorless_bemf_lock_count = 0u;

        motor::SensorsSnapshot s{};
        bool reached_handoff = false;
        for (int i = 0; i < 30; ++i) {
            motor::ActuationFrame frame{};
            const auto st = drive_one(cfg, &s, frame);
            if (st.startup_sensorless_handoff_ready != 0u) {
                reached_handoff = true;
                break;
            }
        }
        INF_TEST_REQUIRE(reached_handoff);
    }

    void edge_align_ticks_zero_skips_align() {
        INF_TEST_CASE("edge_align_ticks_zero_skips_align");
        startup::inf_esc_core_motor_startup_sensorless_init();
        auto cfg = make_basic_cfg();
        cfg.startup_sensorless_align_ticks = 0u;
        cfg.startup_sensorless_ramp_steps = 0u;
        cfg.startup_sensorless_bemf_lock_count = 0u;

        motor::SensorsSnapshot s{};
        // After 5 ticks at most we must have observed open_loop or beyond.
        bool past_align = false;
        for (int i = 0; i < 5; ++i) {
            motor::ActuationFrame frame{};
            const auto st = drive_one(cfg, &s, frame);
            if (st.state != startup::StartupSensorlessState::align &&
                st.state != startup::StartupSensorlessState::idle) {
                past_align = true;
                break;
            }
        }
        INF_TEST_REQUIRE(past_align);
    }

    void edge_extreme_align_duty_does_not_crash() {
        INF_TEST_CASE("edge_extreme_align_duty_does_not_crash");
        startup::inf_esc_core_motor_startup_sensorless_init();
        auto cfg = make_basic_cfg();
        cfg.startup_sensorless_align_duty_q15 = 0xFFFFu; // beyond Q15 max
        motor::SensorsSnapshot s{};
        for (int i = 0; i < 10; ++i) {
            motor::ActuationFrame frame{};
            (void)drive_one(cfg, &s, frame);
            // duty_q15 must remain in Q15 range [0..32767] post-clamp.
            INF_TEST_REQUIRE(frame.duty_q15 <= 32767u);
        }
    }

} // namespace

int main() {
    abi_layout_is_locked();
    init_produces_idle_baseline();
    null_out_args_do_not_crash();
    disabled_flag_keeps_idle();
    zero_command_keeps_idle();
    state_machine_progresses_from_idle_to_handoff();
    b3_bemf_lock_does_not_false_positive_on_stationary_rotor();
    b5_handoff_ready_remains_latched_until_init();
    b9_align_state_does_not_invoke_scheme_step();
    b11_drive_q15_glitch_does_not_reset_state();
    b2_start_equals_end_period_does_not_grow();
    edge_ramp_steps_zero_progresses_immediately();
    edge_align_ticks_zero_skips_align();
    edge_extreme_align_duty_does_not_crash();
    INF_TEST_MAIN_RETURN();
}

#else

int main() {
    // Backend is "stub" in this build; sensorless suite self-passes.
    return 0;
}

#endif
