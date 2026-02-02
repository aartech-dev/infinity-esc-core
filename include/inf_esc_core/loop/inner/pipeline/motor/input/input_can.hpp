#pragma once
/*
 * @file input_can.hpp
 * @brief Internal platform ABI contract for CAN motor input (Core).
 *
 * This header is internal to the selected input backend translation unit.
 * It declares the platform-provided CAN input ABI for motor throttle.
 *
 * The Core motor pipeline consumes unified motor input symbols via api_input.hpp.
 * Exactly one backend TU must be linked to provide those unified symbols.
 *
 * [placeholder-version: input_can.hpp v3]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::input::detail {

    extern "C" {

    // Initialize platform CAN input capture/decoder pipeline.
    void inf_esc_platform_can_init() noexcept;

    // Normalized throttle as Q15 in range [0..32767].
    inf_esc_core::base::u16 inf_esc_platform_can_throttle_q15() noexcept;

    // Platform flags (bitmask). Bits are platform-defined.
    inf_esc_core::base::u32 inf_esc_platform_can_flags() noexcept;

    } // extern "C"

} // namespace inf_esc_core::loop::inner::pipeline::motor::input::detail
