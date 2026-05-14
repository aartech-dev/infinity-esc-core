#pragma once
/**
 * @file input_pwm.hpp
 * @brief Internal platform ABI contract for PWM motor input (Core).
 *
 * Internal to the selected input backend translation unit. Declares the
 * platform-provided PWM input ABI for motor throttle. The Core motor
 * pipeline consumes the unified motor input symbols via api_input.hpp;
 * exactly one backend TU must be linked to provide those unified symbols.
 *
 * Concurrency: single producer (inner loop). HAL accessors are read once
 * per tick by the caller; the platform layer owns any debounce, edge-
 * detect or DMA capture state.
 *
 * [placeholder-version: input_pwm.hpp v5]
 */

#include <inf_esc_core/base/types.hpp>

#if !defined(INF_ESC_PLATFORM_HAL)
#error "INF_ESC_PLATFORM_HAL must be defined for Core HAL ABI."
#endif

// Reject empty -DINF_ESC_PLATFORM_HAL= : defined() above accepts an empty
// expansion which would silently link with no HAL identity. Stringify and
// require a non-empty literal at compile time.
#define INF_ESC_DETAIL_PWM_HAL_TOKEN_(x) #x
#define INF_ESC_DETAIL_PWM_HAL_TOKEN(x) INF_ESC_DETAIL_PWM_HAL_TOKEN_(x)
static_assert(sizeof(INF_ESC_DETAIL_PWM_HAL_TOKEN(INF_ESC_PLATFORM_HAL)) > 1,
    "INF_ESC_PLATFORM_HAL must be a non-empty identifier (e.g. -DINF_ESC_PLATFORM_HAL=<mcu_family_id>; the literal is opaque to Core).");
#undef INF_ESC_DETAIL_PWM_HAL_TOKEN
#undef INF_ESC_DETAIL_PWM_HAL_TOKEN_

namespace inf_esc_core::loop::inner::pipeline::motor::input::detail {

    extern "C" {

    // Link-time revision gate for the platform PWM HAL ABI.
    // The board / MCU repo must define this symbol.
    void inf_esc_core_hal_pwm_api_rev_1() noexcept;

    // Initialize platform PWM input capture / decoder pipeline.
    void inf_esc_core_hal_pwm_init() noexcept;

    // Normalized throttle as Q15 in range [0..32767].
    inf_esc_core::base::u16 inf_esc_core_hal_pwm_throttle_q15() noexcept;

    // Platform flags (bitmask). Bits are platform-defined.
    inf_esc_core::base::u16 inf_esc_core_hal_pwm_flags() noexcept;

    } // extern "C"

} // namespace inf_esc_core::loop::inner::pipeline::motor::input::detail
