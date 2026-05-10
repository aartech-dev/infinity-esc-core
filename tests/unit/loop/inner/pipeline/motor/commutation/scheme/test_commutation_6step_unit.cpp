/**
 * @file test_commutation_6step_unit.cpp
 * @brief Unit + edge tests for the Core 6-step commutation scheme.
 *
 * Covers the sector-to-PhaseState mapping (all six valid sectors), the
 * out-of-range sector safety contract (must NOT energise the motor),
 * NULL-guards on the extern "C" entry, and the rev_1 link-pin.
 *
 * Some assertions are deliberately written to fail on the pre-fix code;
 * comments mark each such case.
 *
 * [placeholder-version: test_commutation_6step_unit.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>
#include <support/inf_test_runner.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

namespace {

    motor_api::SensorsSnapshot make_sensors(motor_api::u8 sector) noexcept {
        motor_api::SensorsSnapshot s{};
        s.sector_0_5 = sector;
        return s;
    }

    bool phase_equals(const motor_api::PhaseState& got,
                      motor_api::PhaseDrive a,
                      motor_api::PhaseDrive b,
                      motor_api::PhaseDrive c) noexcept {
        return got.a == a && got.b == b && got.c == c;
    }

    bool all_floating(const motor_api::PhaseState& p) noexcept {
        return p.a == motor_api::PhaseDrive::floating &&
               p.b == motor_api::PhaseDrive::floating &&
               p.c == motor_api::PhaseDrive::floating;
    }

    void scheme_step(const motor_api::SensorsSnapshot* s,
                     motor_api::ActuationFrame& out) noexcept {
        const motor_api::InputSnapshot in{};
        const motor_api::ControlSnapshot c{};
        motor_api::inf_esc_core_motor_scheme_step(&in, s, &c, &out);
    }

    void six_step_table_sector_0() {
        INF_TEST_CASE("six_step_table_sector_0");
        const auto s = make_sensors(0);
        motor_api::ActuationFrame f{};
        scheme_step(&s, f);
        // Sector 0: A high, B low, C floating.
        INF_TEST_REQUIRE(phase_equals(f.phase,
            motor_api::PhaseDrive::high,
            motor_api::PhaseDrive::low,
            motor_api::PhaseDrive::floating));
        INF_TEST_REQUIRE(f.mode == motor_api::ActuationMode::floating);
    }

    void six_step_table_all_six_sectors() {
        INF_TEST_CASE("six_step_table_all_six_sectors");
        const struct { motor_api::u8 sector; motor_api::PhaseDrive a, b, c; } expected[] = {
            {0, motor_api::PhaseDrive::high,     motor_api::PhaseDrive::low,      motor_api::PhaseDrive::floating},
            {1, motor_api::PhaseDrive::high,     motor_api::PhaseDrive::floating, motor_api::PhaseDrive::low},
            {2, motor_api::PhaseDrive::floating, motor_api::PhaseDrive::high,     motor_api::PhaseDrive::low},
            {3, motor_api::PhaseDrive::low,      motor_api::PhaseDrive::high,     motor_api::PhaseDrive::floating},
            {4, motor_api::PhaseDrive::low,      motor_api::PhaseDrive::floating, motor_api::PhaseDrive::high},
            {5, motor_api::PhaseDrive::floating, motor_api::PhaseDrive::low,      motor_api::PhaseDrive::high},
        };
        for (const auto& e : expected) {
            const auto s = make_sensors(e.sector);
            motor_api::ActuationFrame f{};
            scheme_step(&s, f);
            INF_TEST_REQUIRE(phase_equals(f.phase, e.a, e.b, e.c));
        }
    }

    // SAFETY-CRITICAL: out-of-range sector must NOT energise the motor.
    // The pre-fix code falls through to the default switch arm and treats
    // any value > 5 like sector 5 (C+ B-), which would actively drive
    // current into a misindexed sector and risk over-current / hardware
    // damage. The fix returns all-floating for any sector beyond [0..5].
    void safety_out_of_range_sector_returns_all_floating() {
        INF_TEST_CASE("safety_out_of_range_sector_returns_all_floating");
        const motor_api::u8 bad_sectors[] = {6, 7, 10, 99, 127, 200, 255};
        for (motor_api::u8 bad : bad_sectors) {
            const auto s = make_sensors(bad);
            motor_api::ActuationFrame f{};
            scheme_step(&s, f);
            INF_TEST_REQUIRE(all_floating(f.phase));
        }
    }

    void null_sensors_returns_all_floating() {
        INF_TEST_CASE("null_sensors_returns_all_floating");
        motor_api::ActuationFrame f{};
        const motor_api::InputSnapshot in{};
        const motor_api::ControlSnapshot c{};
        motor_api::inf_esc_core_motor_scheme_step(&in, nullptr, &c, &f);
        INF_TEST_REQUIRE(all_floating(f.phase));
        INF_TEST_REQUIRE(f.mode == motor_api::ActuationMode::floating);
        INF_TEST_REQUIRE_EQ(f.duty_q15, 0u);
        INF_TEST_REQUIRE_EQ(f.flags, 0u);
    }

    void null_out_frame_does_not_crash() {
        INF_TEST_CASE("null_out_frame_does_not_crash");
        const auto s = make_sensors(0);
        const motor_api::InputSnapshot in{};
        const motor_api::ControlSnapshot c{};
        motor_api::inf_esc_core_motor_scheme_step(&in, &s, &c, nullptr);
        INF_TEST_REQUIRE(true);
    }

    void core_scheme_does_not_emit_extension_flags() {
        INF_TEST_CASE("core_scheme_does_not_emit_extension_flags");
        // Core 6-step is a baseline TU: it must not raise the extension
        // flags that modulation reserves for an external commutation
        // provider. apply_actuation must never see per-phase data from
        // Core's commutation_6step.
        const auto s = make_sensors(2);
        motor_api::ActuationFrame f{};
        // Pre-fill the extension fields to verify the scheme does not
        // accidentally inherit them.
        f.flags = motor_api::kActuationFlagBlendQ15Valid |
                  motor_api::kActuationFlagDutyAbcValid;
        f.blend_q15 = 0xABCD;
        scheme_step(&s, f);
        INF_TEST_REQUIRE_EQ(f.flags & motor_api::kActuationFlagBlendQ15Valid, 0u);
        INF_TEST_REQUIRE_EQ(f.flags & motor_api::kActuationFlagDutyAbcValid, 0u);
        INF_TEST_REQUIRE_EQ(f.blend_q15, 0u);
    }

    void scheme_init_is_idempotent() {
        INF_TEST_CASE("scheme_init_is_idempotent");
        for (int i = 0; i < 16; ++i) {
            motor_api::inf_esc_core_motor_scheme_init();
        }
        INF_TEST_REQUIRE(true);
    }

    void rev_symbol_is_link_pinned() {
        INF_TEST_CASE("rev_symbol_is_link_pinned");
        // Post-fix: extern "C" rev_1 symbol exists and is pinned by the
        // header init() inline. Pre-fix this test fails to link.
        motor_api::inf_esc_core_motor_scheme_api_rev_1();
        INF_TEST_REQUIRE(true);
    }

    void deterministic_repeated_call_for_same_sector() {
        INF_TEST_CASE("deterministic_repeated_call_for_same_sector");
        const auto s = make_sensors(3);
        motor_api::ActuationFrame f1{};
        motor_api::ActuationFrame f2{};
        scheme_step(&s, f1);
        scheme_step(&s, f2);
        INF_TEST_REQUIRE(phase_equals(f1.phase, f2.phase.a, f2.phase.b, f2.phase.c));
        INF_TEST_REQUIRE_EQ(f1.duty_q15, f2.duty_q15);
        INF_TEST_REQUIRE_EQ(f1.flags, f2.flags);
    }

    // -------------------------------------------------------------------------
    // Edge / break attempts.
    // -------------------------------------------------------------------------

    void edge_pre_filled_frame_is_overwritten_to_safe_state() {
        INF_TEST_CASE("edge_pre_filled_frame_is_overwritten_to_safe_state");
        // A frame carrying stale drive content must be reset by scheme_step
        // before the new phase pattern is applied.
        const auto s = make_sensors(1);
        motor_api::ActuationFrame f{};
        f.mode = motor_api::ActuationMode::drive;
        f.duty_q15 = 31000u;
        f.phase.a = motor_api::PhaseDrive::low; // wrong for sector 1
        f.phase.b = motor_api::PhaseDrive::high;
        f.phase.c = motor_api::PhaseDrive::high;
        f.flags = 0xDEADBEEFu;

        scheme_step(&s, f);

        // Mode must be floating (commutation does not set mode).
        INF_TEST_REQUIRE(f.mode == motor_api::ActuationMode::floating);
        // Phase must match sector 1 (A high, B floating, C low).
        INF_TEST_REQUIRE(phase_equals(f.phase,
            motor_api::PhaseDrive::high,
            motor_api::PhaseDrive::floating,
            motor_api::PhaseDrive::low));
        // Duty / flags fully reset.
        INF_TEST_REQUIRE_EQ(f.duty_q15, 0u);
        INF_TEST_REQUIRE_EQ(f.flags, 0u);
    }

    void edge_rapid_sector_walk_full_revolution() {
        INF_TEST_CASE("edge_rapid_sector_walk_full_revolution");
        // 6 cycles through the table; each call must produce the documented
        // phase pattern with no carry-over from the previous call (TU is
        // stateless).
        const motor_api::u8 walk[] = {0,1,2,3,4,5, 0,1,2,3,4,5, 5,4,3,2,1,0};
        for (motor_api::u8 sec : walk) {
            const auto s = make_sensors(sec);
            motor_api::ActuationFrame f{};
            scheme_step(&s, f);
            // Exactly one phase must be high, exactly one must be low,
            // and exactly one must be floating in every valid sector.
            int n_high = (f.phase.a == motor_api::PhaseDrive::high) +
                         (f.phase.b == motor_api::PhaseDrive::high) +
                         (f.phase.c == motor_api::PhaseDrive::high);
            int n_low  = (f.phase.a == motor_api::PhaseDrive::low) +
                         (f.phase.b == motor_api::PhaseDrive::low) +
                         (f.phase.c == motor_api::PhaseDrive::low);
            int n_flt  = (f.phase.a == motor_api::PhaseDrive::floating) +
                         (f.phase.b == motor_api::PhaseDrive::floating) +
                         (f.phase.c == motor_api::PhaseDrive::floating);
            INF_TEST_REQUIRE_EQ(n_high, 1);
            INF_TEST_REQUIRE_EQ(n_low, 1);
            INF_TEST_REQUIRE_EQ(n_flt, 1);
        }
    }

    void edge_safety_uniformly_safe_for_all_u8_values() {
        INF_TEST_CASE("edge_safety_uniformly_safe_for_all_u8_values");
        // Brute-force every u8 sector value; every value not in [0..5]
        // must produce all-floating output. No exceptions.
        for (unsigned v = 0; v < 256u; ++v) {
            const auto s = make_sensors(static_cast<motor_api::u8>(v));
            motor_api::ActuationFrame f{};
            scheme_step(&s, f);
            if (v <= 5u) {
                int n_high = (f.phase.a == motor_api::PhaseDrive::high) +
                             (f.phase.b == motor_api::PhaseDrive::high) +
                             (f.phase.c == motor_api::PhaseDrive::high);
                INF_TEST_REQUIRE_EQ(n_high, 1);
            } else {
                INF_TEST_REQUIRE(all_floating(f.phase));
            }
        }
    }

} // namespace

int main() {
    six_step_table_sector_0();
    six_step_table_all_six_sectors();
    safety_out_of_range_sector_returns_all_floating();
    null_sensors_returns_all_floating();
    null_out_frame_does_not_crash();
    core_scheme_does_not_emit_extension_flags();
    scheme_init_is_idempotent();
    rev_symbol_is_link_pinned();
    deterministic_repeated_call_for_same_sector();
    edge_pre_filled_frame_is_overwritten_to_safe_state();
    edge_rapid_sector_walk_full_revolution();
    edge_safety_uniformly_safe_for_all_u8_values();
    INF_TEST_MAIN_RETURN();
}
