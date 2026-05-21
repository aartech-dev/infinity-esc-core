/**
 * @file test_input_pwm_smoke.cpp
 * @brief Smoke test for the PWM motor input backend (Core).
 *
 * 4096 ticks of pseudo-random throttle / flag values driven through the
 * mock platform PWM HAL. Surfaces crashes or invariant breaks; field-level
 * semantics belong to the unit suite.
 *
 * [placeholder-version: test_input_pwm_smoke.cpp v2]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_input.hpp>
#include <support/inf_test_runner.hpp>

#if defined(INF_ESC_TEST_INPUT_PROFILE_PWM)

#include <support/mock_hal_pwm.hpp>

namespace api_input = inf_esc_core::loop::inner::pipeline::motor::api::input;
namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

int main() {
    INF_TEST_CASE("input_pwm_smoke");
    inf_test::mock_hal_pwm::reset();
    api_input::init();

    inf_esc_core::base::u32 seed = 0x5A5A5A5Au;
    auto next = [&seed]() noexcept {
        seed = seed * 1103515245u + 12345u;
        return seed;
    };

    constexpr unsigned kTicks = 4096u;
    for (unsigned i = 0; i < kTicks; ++i) {
        // Drive the entire u16 range so the defensive Q15 saturation in
        // api_input::command_q15() is exercised at the boundaries too.
        const motor_api::u16 t = static_cast<motor_api::u16>(next() & 0xFFFFu);
        const motor_api::u16 f = static_cast<motor_api::u16>(next() & 0xFFFFu);
        inf_test::mock_hal_pwm::set_throttle_q15(t);
        inf_test::mock_hal_pwm::set_flags(f);

        motor_api::InputSnapshot snap{};
        api_input::make_snapshot(snap);

        // Expected: any HAL value above Q15 max saturates to 0x7FFF.
        const motor_api::u16 expected_q = (t > static_cast<motor_api::u16>(0x7FFFu))
            ? static_cast<motor_api::u16>(0x7FFFu)
            : t;
        INF_TEST_REQUIRE_EQ(snap.command_q15, expected_q);
        INF_TEST_REQUIRE_EQ(snap.flags, f);
        INF_TEST_REQUIRE_EQ(snap.erpm_q16, 0u);
    }

    INF_TEST_MAIN_RETURN();
}

#else

int main() { return 0; }

#endif
