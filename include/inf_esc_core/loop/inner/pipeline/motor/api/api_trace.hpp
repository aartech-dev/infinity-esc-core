#pragma once
/**
 * @file api_trace.hpp
 * @brief Motor pipeline determinism trace contract (Core).
 *
 * Provides tick-based latency telemetry for the inner-loop motor pipeline:
 *  - input snapshot -> apply_actuation
 *  - ADC snapshot   -> apply_actuation
 *
 * Two layers in one header:
 *  - loop:: produces the unified `inf_esc_core_motor_trace_*` symbols
 *    consumed by the orchestrator. Stable internal contract.
 *  - detail:: declares the sink ABI; exactly one sink TU must be linked
 *    to provide those symbols. Selected by CMake.
 *
 * Concurrency: single producer (inner loop). The sink may itself be
 * lock-free or mutex-protected; that is a sink-internal concern.
 *
 * Hot path: on_sample() runs once per tick on the inner-loop side. The
 * default sinks are call-thru and the compiler typically inlines them
 * under LTO.
 *
 * [placeholder-version: api_trace.hpp v2]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::trace::api {

    using base::u8;
    using base::u16;
    using base::u32;

    static constexpr u8 kMotorTraceFlagAdcSnapshotPresent = static_cast<u8>(1u << 0);
    static constexpr u8 kMotorTraceFlagActuationApplied = static_cast<u8>(1u << 1);
    static constexpr u8 kMotorTraceFlagFailSafeCutoff = static_cast<u8>(1u << 2);
    static constexpr u8 kMotorTraceFlagStartupActuation = static_cast<u8>(1u << 3);

    struct MotorTraceSample {
        u32 tick_seq = 0;

        // Tick-domain timestamps.
        u32 input_sample_tick = 0;
        u32 adc_sample_tick = 0;
        u32 apply_tick = 0;

        // Latencies in tick units (expected to be 0 on deterministic same-tick path).
        u16 input_latency_ticks = 0;
        u16 adc_latency_ticks = 0;

        // Captured values for correlation.
        u16 input_command_q15 = 0;
        u16 input_flags = 0;
        u16 adc_vbus_raw = 0;
        u16 adc_itotal_raw = 0;
        u16 duty_q15 = 0;

        u8 requested_action = 0;
        u8 applied_action = 0;
        u8 startup_active = 0;
        u8 trace_flags = 0;
    };

    namespace detail {

        extern "C" {

        void inf_esc_core_motor_trace_sink_api_rev_1() noexcept;

        void inf_esc_core_motor_trace_sink_init() noexcept;

        void inf_esc_core_motor_trace_sink_on_sample(const MotorTraceSample* sample) noexcept;

        } // extern "C"

    } // namespace detail

    namespace loop {

        extern "C" {

        void inf_esc_core_motor_trace_init() noexcept;

        void inf_esc_core_motor_trace_on_sample(const MotorTraceSample* sample) noexcept;

        } // extern "C"

    } // namespace loop

} // namespace inf_esc_core::loop::inner::pipeline::motor::trace::api
