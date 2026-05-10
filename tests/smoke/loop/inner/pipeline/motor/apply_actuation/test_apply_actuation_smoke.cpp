/**
 * @file test_apply_actuation_smoke.cpp
 * @brief Smoke test for the unified Core apply-actuation entry.
 *
 * 4096 frames pushed through apply_actuation. On host the entry is a
 * no-op, but the inline wrapper still has to round-trip the rev pin and
 * the unified entry without crashing or breaking invariants.
 *
 * [placeholder-version: test_apply_actuation_smoke.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_apply_actuation.hpp>
#include <support/inf_test_runner.hpp>

namespace inner_api = inf_esc_core::loop::inner::api;
namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

int main() {
    INF_TEST_CASE("apply_actuation_smoke");

    motor_api::ActuationFrame f{};
    inf_esc_core::base::u32 seed = 0xC0DECAFEu;
    auto next = [&seed]() noexcept {
        seed = seed * 1103515245u + 12345u;
        return seed;
    };

    constexpr unsigned kFrames = 4096u;
    for (unsigned i = 0; i < kFrames; ++i) {
        switch (next() % 3u) {
            case 0: f.mode = motor_api::ActuationMode::floating; break;
            case 1: f.mode = motor_api::ActuationMode::drive;    break;
            default: f.mode = motor_api::ActuationMode::brake;   break;
        }
        f.duty_q15 = static_cast<motor_api::u16>(next() & 0x7FFFu);
        inner_api::apply_actuation(&f);
    }

    INF_TEST_MAIN_RETURN();
}
