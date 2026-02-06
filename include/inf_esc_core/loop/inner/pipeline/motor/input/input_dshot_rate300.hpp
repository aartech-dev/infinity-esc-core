#pragma once
/*
 * @file input_dshot_rate300.hpp
 * @brief Internal platform ABI contract for DShot300 motor input (Core).
 *
 * This header is internal to the selected input backend translation unit.
 * It declares the platform-provided DShot300 capture/decoder ABI.
 *
 * The Core motor pipeline consumes unified motor input symbols via api_input.hpp.
 * Exactly one backend TU must be linked to provide those unified symbols.
 *
 * [placeholder-version: input_dshot_rate300.hpp v2]
 */

#include <inf_esc_core/base/types.hpp>

#if !defined(INF_ESC_PLATFORM_HAL)
#error "INF_ESC_PLATFORM_HAL must be defined for Core HAL ABI."
#endif

namespace inf_esc_core::loop::inner::pipeline::motor::input::detail {

    extern "C" {

    // Initialize platform DShot300 capture and decoder pipeline.
    void inf_esc_core_hal_dshot300_init() noexcept;

    // Normalized throttle as Q15 in range [0..32767].
    inf_esc_core::base::u16 inf_esc_core_hal_dshot300_throttle_q15() noexcept;

    // Platform flags (bitmask).
    inf_esc_core::base::u16 inf_esc_core_hal_dshot300_flags() noexcept;

    } // extern "C"

} // namespace inf_esc_core::loop::inner::pipeline::motor::input::detail
