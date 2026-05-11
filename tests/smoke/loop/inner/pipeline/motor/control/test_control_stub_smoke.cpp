/**
 * @file test_control_stub_smoke.cpp
 * @brief Smoke test for the Core motor control stub baseline.
 *
 * 4096 ticks of pseudo-random input drive into the stub. Asserts that
 * the per-tick output stays inside its documented envelope (drive in Q15
 * range, brake = 0, torque = full, flags = 0).
 *
 * [placeholder-version: test_control_stub_smoke.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_pipeline_snapshots.hpp>
#include <support/inf_test_runner.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;
namespace cfg_api = inf_esc_core::loop::inner::pipeline::api;

extern "C" void inf_esc_core_motor_control_update(
    const motor_api::PipelineConfigSnapshot*,
    motor_api::PipelinePersistentState*,
    motor_api::PipelineStateSnapshot*) noexcept;

int main() {
    INF_TEST_CASE("control_stub_smoke");
    motor_api::PipelineStateSnapshot st{};
    motor_api::PipelinePersistentState rt{};

    inf_esc_core::base::u32 seed = 0xCAFEF00Du;
    auto next = [&seed]() noexcept {
        seed = seed * 1103515245u + 12345u;
        return seed;
    };

    constexpr unsigned kTicks = 4096u;
    for (unsigned i = 0; i < kTicks; ++i) {
        st.input.command_q15 = static_cast<motor_api::u16>(next() & 0xFFFFu);
        inf_esc_core_motor_control_update(nullptr, &rt, &st);
        INF_TEST_REQUIRE(st.control.drive_q15 <= cfg_api::kMaxQ15);
        INF_TEST_REQUIRE_EQ(st.brake_strength_q15, 0u);
        INF_TEST_REQUIRE_EQ(st.torque_limit_q15, cfg_api::kMaxQ15);
        INF_TEST_REQUIRE_EQ(st.control.flags, 0u);
    }

    INF_TEST_MAIN_RETURN();
}
