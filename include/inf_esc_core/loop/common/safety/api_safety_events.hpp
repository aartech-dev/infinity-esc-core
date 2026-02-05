#pragma once
/*
 * @file api_safety_events.hpp
 * @brief Safety events ring buffer contract (Core).
 *
 * Safety publishes fixed-size events into a non-blocking ring buffer.
 * Watchdog drains them in the outer loop.
 *
 * The actual storage/implementation is selected at build time by linking exactly one
 * safety_events TU (enabled or noop).
 *
 * [placeholder-version: api_safety_events.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::loop::common::safety::api {

    using base::u8;

    // Compile-time capacity hint for enabled implementation.
    // The implementation may choose to ignore this, but Core policy expects a bounded queue.
#ifndef INF_ESC_SAFETY_EVENT_QUEUE_CAPACITY
#define INF_ESC_SAFETY_EVENT_QUEUE_CAPACITY 64
#endif

    // Returns 1 if the queue is enabled, 0 if noop build.
    // This is a compile-time constant in the selected TU.
    u8 events_enabled() noexcept;

} // namespace inf_esc_core::loop::common::safety::api
