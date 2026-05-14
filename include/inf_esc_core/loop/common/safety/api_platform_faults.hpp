#pragma once
/**
 * @file api_platform_faults.hpp
 * @brief Board-level hardware fault signals (Core platform ABI).
 *
 * This header defines a minimal C ABI for fast hardware "trip" signals.
 * Implementations are provided by the board/MCU repo (platform layer).
 *
 * [placeholder-version: api_platform_faults.hpp v4]
 */

#include <inf_esc_core/base/types.hpp>

#if !defined(INF_ESC_PLATFORM_HAL)
#error "INF_ESC_PLATFORM_HAL must be defined for Core HAL ABI."
#endif

// Reject empty -DINF_ESC_PLATFORM_HAL= : defined() above accepts an empty
// expansion which would silently link with no HAL identity. Stringify the
// macro and require a non-empty literal at compile time.
#define INF_ESC_DETAIL_HAL_TOKEN_(x) #x
#define INF_ESC_DETAIL_HAL_TOKEN(x) INF_ESC_DETAIL_HAL_TOKEN_(x)
static_assert(sizeof(INF_ESC_DETAIL_HAL_TOKEN(INF_ESC_PLATFORM_HAL)) > 1,
    "INF_ESC_PLATFORM_HAL must be a non-empty identifier (e.g. -DINF_ESC_PLATFORM_HAL=<mcu_family_id>; the literal is opaque to Core).");
#undef INF_ESC_DETAIL_HAL_TOKEN
#undef INF_ESC_DETAIL_HAL_TOKEN_

extern "C" {

/**
 * @brief Link-time revision gate for platform faults ABI rev 1.
 *
 * The board/MCU repo must define this symbol.
 */
void inf_esc_core_hal_faults_api_rev_1() noexcept;

/**
 * @brief Returns 1 if hardware PWM break (BKIN) is latched, otherwise 0.
 */
inf_esc_core::base::u8 inf_esc_core_hal_fault_bkin_latched() noexcept;

/**
 * @brief Returns 1 if gate driver nFAULT pin is active, otherwise 0.
 */
inf_esc_core::base::u8 inf_esc_core_hal_fault_gate_active() noexcept;

} // extern "C"
