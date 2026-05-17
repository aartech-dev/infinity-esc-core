#pragma once
/**
 * @file input_can.hpp
 * @brief Internal platform ABI contract for CAN motor input (Core).
 *
 * Internal to the selected input backend translation unit. Declares the
 * platform-provided CAN input ABI for motor throttle. The Core motor
 * pipeline consumes the unified motor input symbols via api_input.hpp;
 * exactly one backend TU must be linked to provide those unified symbols.
 *
 * Concurrency: single producer (inner loop). HAL accessors are read once
 * per tick; the platform layer owns the CAN driver / mailbox / decoder
 * state.
 *
 * [placeholder-version: input_can.hpp v5]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::input::detail {

    extern "C" {

    // Link-time revision gate for the platform CAN HAL ABI.
    // The board / MCU repo must define this symbol.
    void inf_esc_core_hal_can_api_rev_1() noexcept;

    // Initialize platform CAN input capture/decoder pipeline.
    void inf_esc_core_hal_can_init() noexcept;

    // Normalized throttle as Q15 in range [0..32767].
    inf_esc_core::base::u16 inf_esc_core_hal_can_throttle_q15() noexcept;

    // Platform flags (bitmask). Bits are platform-defined.
    inf_esc_core::base::u16 inf_esc_core_hal_can_flags() noexcept;

    } // extern "C"

} // namespace inf_esc_core::loop::inner::pipeline::motor::input::detail
