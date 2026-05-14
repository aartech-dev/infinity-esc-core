#pragma once
/**
 * @file input_dshot_rate600.hpp
 * @brief Internal platform ABI contract for DShot600 motor input (Core).
 *
 * Internal to the selected input backend translation unit. Declares the
 * platform-provided DShot600 capture/decoder ABI. The Core motor pipeline
 * consumes the unified motor input symbols via api_input.hpp; exactly one
 * backend TU must be linked to provide those unified symbols.
 *
 * Concurrency: single producer (inner loop). HAL accessors are read once
 * per tick; the platform layer owns capture/DMA/decoder state.
 *
 * [placeholder-version: input_dshot_rate600.hpp v5]
 */

#include <inf_esc_core/base/types.hpp>

#if !defined(INF_ESC_PLATFORM_HAL)
#error "INF_ESC_PLATFORM_HAL must be defined for Core HAL ABI."
#endif

// Reject empty -DINF_ESC_PLATFORM_HAL= : defined() above accepts an empty
// expansion which would silently link with no HAL identity.
#define INF_ESC_DETAIL_DSHOT600_HAL_TOKEN_(x) #x
#define INF_ESC_DETAIL_DSHOT600_HAL_TOKEN(x) INF_ESC_DETAIL_DSHOT600_HAL_TOKEN_(x)
static_assert(sizeof(INF_ESC_DETAIL_DSHOT600_HAL_TOKEN(INF_ESC_PLATFORM_HAL)) > 1,
    "INF_ESC_PLATFORM_HAL must be a non-empty identifier (e.g. -DINF_ESC_PLATFORM_HAL=<mcu_family_id>; the literal is opaque to Core).");
#undef INF_ESC_DETAIL_DSHOT600_HAL_TOKEN
#undef INF_ESC_DETAIL_DSHOT600_HAL_TOKEN_

namespace inf_esc_core::loop::inner::pipeline::motor::input::detail {

    extern "C" {

    // Link-time revision gate for the platform DShot600 HAL ABI.
    void inf_esc_core_hal_dshot600_api_rev_1() noexcept;

    // Initialize platform DShot600 capture/decoder pipeline.
    void inf_esc_core_hal_dshot600_init() noexcept;

    // Normalized throttle as Q15 in range [0..32767].
    inf_esc_core::base::u16 inf_esc_core_hal_dshot600_throttle_q15() noexcept;

    // Platform flags (bitmask). Bits are platform-defined.
    inf_esc_core::base::u16 inf_esc_core_hal_dshot600_flags() noexcept;

    } // extern "C"

} // namespace inf_esc_core::loop::inner::pipeline::motor::input::detail
