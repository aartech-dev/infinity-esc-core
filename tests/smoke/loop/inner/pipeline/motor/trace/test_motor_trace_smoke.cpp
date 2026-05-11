/**
 * @file test_motor_trace_smoke.cpp
 * @brief Smoke test for the motor determinism trace wrapper (Core).
 *
 * 4096 pseudo-random samples pushed through the wrapper into the
 * recordable mock sink. Surfaces wrapper-side regressions (NULL panics,
 * argument shuffling, partial copies); field-level semantics belong to
 * the unit suite.
 *
 * [placeholder-version: test_motor_trace_smoke.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_trace.hpp>
#include <support/inf_test_runner.hpp>
#include <support/mock_motor_trace_sink.hpp>

namespace trace_api = inf_esc_core::loop::inner::pipeline::motor::trace::api;

extern "C" {
    void inf_esc_core_motor_trace_init() noexcept;
    void inf_esc_core_motor_trace_on_sample(const trace_api::MotorTraceSample* sample) noexcept;
}

int main() {
    INF_TEST_CASE("motor_trace_smoke");

    inf_test::mock_motor_trace_sink::reset();
    inf_esc_core_motor_trace_init();

    inf_esc_core::base::u32 seed = 0xA5A5A5A5u;
    auto next = [&seed]() noexcept {
        seed = seed * 1103515245u + 12345u;
        return seed;
    };

    constexpr inf_esc_core::base::u32 kSamples = 4096u;
    for (inf_esc_core::base::u32 i = 0u; i < kSamples; ++i) {
        trace_api::MotorTraceSample s{};
        s.tick_seq = i;
        s.input_sample_tick = next();
        s.adc_sample_tick = next();
        s.apply_tick = next();
        s.input_latency_ticks = static_cast<inf_esc_core::base::u16>(next() & 0xFFFFu);
        s.adc_latency_ticks = static_cast<inf_esc_core::base::u16>(next() & 0xFFFFu);
        s.input_command_q15 = static_cast<inf_esc_core::base::u16>(next() & 0x7FFFu);
        s.input_flags = static_cast<inf_esc_core::base::u16>(next() & 0xFFFFu);
        s.adc_vbus_raw = static_cast<inf_esc_core::base::u16>(next() & 0xFFFFu);
        s.adc_itotal_raw = static_cast<inf_esc_core::base::u16>(next() & 0xFFFFu);
        s.duty_q15 = static_cast<inf_esc_core::base::u16>(next() & 0x7FFFu);
        s.requested_action = static_cast<inf_esc_core::base::u8>(next() & 0xFFu);
        s.applied_action = static_cast<inf_esc_core::base::u8>(next() & 0xFFu);
        s.startup_active = static_cast<inf_esc_core::base::u8>(next() & 0x1u);
        s.trace_flags = static_cast<inf_esc_core::base::u8>(next() & 0xFFu);
        inf_esc_core_motor_trace_on_sample(&s);

        // Spot-check correlation: the latest stored sample's tick_seq must
        // match this iteration; if the wrapper started losing samples or
        // shuffling them this assertion would fire fast.
        INF_TEST_REQUIRE_EQ(inf_test::mock_motor_trace_sink::last_sample().tick_seq, i);
    }

    INF_TEST_REQUIRE_EQ(inf_test::mock_motor_trace_sink::sample_count(), kSamples);

    // Mix in occasional null samples to confirm the wrapper short-circuits
    // them even after extended use.
    for (inf_esc_core::base::u32 i = 0u; i < 256u; ++i) {
        inf_esc_core_motor_trace_on_sample(nullptr);
    }
    INF_TEST_REQUIRE_EQ(inf_test::mock_motor_trace_sink::sample_count(), kSamples);
    INF_TEST_REQUIRE_EQ(inf_test::mock_motor_trace_sink::null_sample_count(), 0u);

    INF_TEST_MAIN_RETURN();
}
