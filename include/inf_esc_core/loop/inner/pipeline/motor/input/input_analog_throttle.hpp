#pragma once
/**
 * @file input_analog_throttle.hpp
 * @brief Internal platform ABI contract for analog-throttle motor input (Core).
 *
 * Per ADR 0008. Parallel family to input_pwm.hpp — declares the
 * platform-provided analog-throttle HAL ABI consumed by a sibling
 * input backend TU (`input_analog_throttle.cpp`). The throttle path
 * here reads a DC voltage off an ADC channel scaled into Q15 by the
 * board's analog_min/analog_max thresholds. This is distinct from
 * `input_pwm.hpp` which captures a servo-style 1-2 ms pulse and
 * leaves the existing pwm family untouched for boards that still
 * need it.
 *
 * Selection contract: at most one motor input backend TU is linked
 * per build. The board / motor-input cmake hook picks the TU that
 * matches `INF_ESC_INPUT_PROFILE` (`pwm` -> input_pwm.cpp,
 * `analog` -> input_analog_throttle.cpp, etc).
 *
 * Concurrency: single producer (inner loop). HAL accessors are read
 * once per tick by the caller; the platform layer owns any ADC
 * sequencer / DMA state.
 *
 * [placeholder-version: input_analog_throttle.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::input::detail {

    extern "C" {

    // Link-time revision gate for the platform analog-throttle HAL ABI.
    // The board / MCU repo must define this symbol.
    void inf_esc_core_hal_analog_throttle_api_rev_1() noexcept;

    // Initialise the platform analog-throttle ADC sampling path.
    void inf_esc_core_hal_analog_throttle_init() noexcept;

    // Normalised analog throttle as Q15 in range [0..32767].
    inf_esc_core::base::u16 inf_esc_core_hal_analog_throttle_q15() noexcept;

    // Platform flags (bitmask). Bits are platform-defined; typical
    // bits include below_min, above_max, config_invalid.
    inf_esc_core::base::u16 inf_esc_core_hal_analog_throttle_flags() noexcept;

    } // extern "C"

} // namespace inf_esc_core::loop::inner::pipeline::motor::input::detail
