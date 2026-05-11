/**
 * @file test_commutation_6step_smoke.cpp
 * @brief Smoke test for the Core 6-step commutation scheme.
 *
 * 4096 ticks across pseudo-random sectors. Surfaces crashes, infinite
 * loops, or invariants broken by build-time changes.
 *
 * [placeholder-version: test_commutation_6step_smoke.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>
#include <support/inf_test_runner.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

int main() {
    INF_TEST_CASE("commutation_6step_smoke");

    motor_api::inf_esc_core_motor_scheme_init();

    motor_api::InputSnapshot in{};
    motor_api::ControlSnapshot c{};
    motor_api::SensorsSnapshot s{};
    motor_api::ActuationFrame f{};

    inf_esc_core::base::u32 seed = 0xA1B2C3D4u;
    auto next = [&seed]() noexcept {
        seed = seed * 1103515245u + 12345u;
        return seed;
    };

    constexpr unsigned kTicks = 4096u;
    for (unsigned i = 0; i < kTicks; ++i) {
        // Mix of valid and invalid sectors so smoke also exercises the
        // safety-default arm.
        s.sector_0_5 = static_cast<motor_api::u8>(next() & 0x07u);

        motor_api::inf_esc_core_motor_scheme_step(&in, &s, &c, &f);

        INF_TEST_REQUIRE(f.mode == motor_api::ActuationMode::floating);
        // The Core scheme never raises the extension flags.
        INF_TEST_REQUIRE_EQ(f.flags, 0u);
        INF_TEST_REQUIRE_EQ(f.duty_q15, 0u);
    }

    INF_TEST_MAIN_RETURN();
}
