#pragma once
/**
 * @file mock_motor_trace_sink.hpp
 * @brief Test-side recordable sink for the motor trace ABI.
 *
 * Provides the `inf_esc_core_motor_trace_sink_*` C symbols defined in
 * api_trace.hpp so a trace test binary can link the production wrapper
 * (motor_trace.cpp) without pulling in the real local / null /
 * unified_state sinks. Counts init / on_sample calls and stores the most
 * recent sample for assertion.
 *
 * [placeholder-version: mock_motor_trace_sink.hpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_trace.hpp>

namespace inf_test::mock_motor_trace_sink {

    void reset() noexcept;

    inf_esc_core::base::u32 init_count() noexcept;
    inf_esc_core::base::u32 rev_call_count() noexcept;
    inf_esc_core::base::u32 sample_count() noexcept;
    inf_esc_core::base::u32 null_sample_count() noexcept;

    const inf_esc_core::loop::inner::pipeline::motor::trace::api::MotorTraceSample&
        last_sample() noexcept;

} // namespace inf_test::mock_motor_trace_sink
