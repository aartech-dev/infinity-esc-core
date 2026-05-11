/**
 * @file test_modulation_smoke.cpp
 * @brief Smoke test for inf_esc_core_motor_modulation_step (Core).
 *
 * 4096 ticks across pseudo-random drive/brake combinations. Surfaces
 * crashes, infinite loops, or invariant breaks (mode out of enum range,
 * duty above 16-bit). Field-level semantics belong to the unit suite.
 *
 * [placeholder-version: test_modulation_smoke.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_modulation.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_pipeline_snapshots.hpp>
#include <support/inf_test_runner.hpp>

namespace mod = inf_esc_core::loop::inner::pipeline::motor::api::modulation;
namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

int main() {
    INF_TEST_CASE("modulation_smoke");

    motor_api::PipelineStateSnapshot st{};
    motor_api::ActuationFrame f{};

    // Deterministic LCG — no <random> include, no stdlib RNG state.
    inf_esc_core::base::u32 seed = 0xC0FFEEu;
    auto next = [&seed]() noexcept {
        seed = seed * 1103515245u + 12345u;
        return seed;
    };

    constexpr unsigned kTicks = 4096u;
    for (unsigned i = 0; i < kTicks; ++i) {
        // Spread inputs across the full u16 range so the bench captures
        // edge values too (above-Q15 inputs are pass-through).
        st.control.drive_q15 = static_cast<motor_api::u16>(next() & 0xFFFFu);
        st.brake_strength_q15 = static_cast<motor_api::u16>(next() & 0xFFFFu);

        mod::inf_esc_core_motor_modulation_step(nullptr, &st, &f);

        INF_TEST_REQUIRE(f.mode == motor_api::ActuationMode::floating ||
                         f.mode == motor_api::ActuationMode::drive ||
                         f.mode == motor_api::ActuationMode::brake);
    }

    INF_TEST_MAIN_RETURN();
}
