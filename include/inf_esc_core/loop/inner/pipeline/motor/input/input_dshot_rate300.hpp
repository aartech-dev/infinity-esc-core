#pragma once
/**
 * @file input_dshot_rate300.hpp
 * @brief Internal platform ABI contract for DShot300 motor input (Core).
 *
 * Internal to the selected input backend translation unit. Declares the
 * platform-provided DShot300 capture/decoder ABI. The Core motor pipeline
 * consumes the unified motor input symbols via api_input.hpp; exactly one
 * backend TU must be linked to provide those unified symbols.
 *
 * Concurrency: single producer (inner loop). HAL accessors are read once
 * per tick; the platform layer owns capture/DMA/decoder state.
 *
 * [placeholder-version: input_dshot_rate300.hpp v3]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::input::detail {

    extern "C" {

    // Link-time revision gate for the platform DShot300 HAL ABI.
    void inf_esc_core_hal_dshot300_api_rev_1() noexcept;

    // Initialize platform DShot300 capture/decoder pipeline.
    void inf_esc_core_hal_dshot300_init() noexcept;

    // Normalized throttle as Q15 in range [0..32767].
    inf_esc_core::base::u16 inf_esc_core_hal_dshot300_throttle_q15() noexcept;

    // Platform flags (bitmask). Bits are platform-defined.
    inf_esc_core::base::u16 inf_esc_core_hal_dshot300_flags() noexcept;

    } // extern "C"

} // namespace inf_esc_core::loop::inner::pipeline::motor::input::detail
