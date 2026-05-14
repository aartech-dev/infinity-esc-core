#pragma once
/**
 * @file motor_trace_hal.hpp
 * @brief Internal platform ABI contract for the local motor-trace storage backend (Core).
 *
 * Internal to the local-storage trace sink TU. Declares the platform-
 * provided storage ABI that the sink delegates to. The Core motor pipeline
 * consumes the unified motor trace sink symbols via api_trace.hpp; exactly
 * one sink TU must be linked to provide those symbols.
 *
 * Concurrency: single producer (inner loop). The platform layer owns any
 * ring-buffer / DMA / flash state.
 *
 * [placeholder-version: motor_trace_hal.hpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_trace.hpp>

#if !defined(INF_ESC_PLATFORM_HAL)
#error "INF_ESC_PLATFORM_HAL must be defined for Core HAL ABI."
#endif

// Reject empty -DINF_ESC_PLATFORM_HAL= : defined() above accepts an empty
// expansion which would silently link with no HAL identity.
#define INF_ESC_DETAIL_TRACE_HAL_TOKEN_(x) #x
#define INF_ESC_DETAIL_TRACE_HAL_TOKEN(x) INF_ESC_DETAIL_TRACE_HAL_TOKEN_(x)
static_assert(sizeof(INF_ESC_DETAIL_TRACE_HAL_TOKEN(INF_ESC_PLATFORM_HAL)) > 1,
    "INF_ESC_PLATFORM_HAL must be a non-empty identifier (e.g. -DINF_ESC_PLATFORM_HAL=<mcu_family_id>; the literal is opaque to Core).");
#undef INF_ESC_DETAIL_TRACE_HAL_TOKEN
#undef INF_ESC_DETAIL_TRACE_HAL_TOKEN_

namespace inf_esc_core::loop::inner::pipeline::motor::trace::detail {

    extern "C" {

    // Link-time revision gate for the platform motor trace HAL ABI.
    // The board / MCU repo must define this symbol.
    void inf_esc_core_hal_motor_trace_api_rev_1() noexcept;

    // Initialize the platform trace storage backend (ring buffer, DMA, etc).
    void inf_esc_core_hal_motor_trace_init() noexcept;

    // Persist a single trace sample. The pointer is non-null when the sink
    // forwards from the inner-loop producer; HAL implementations may treat
    // null defensively but the contract is non-null.
    void inf_esc_core_hal_motor_trace_store_sample(
        const inf_esc_core::loop::inner::pipeline::motor::trace::api::MotorTraceSample* sample) noexcept;

    } // extern "C"

} // namespace inf_esc_core::loop::inner::pipeline::motor::trace::detail
