#pragma once
/**
 * @file api_safety_events.hpp
 * @brief Safety events ring buffer contract (Core).
 *
 * Safety publishes fixed-size events into a non-blocking ring buffer.
 * Watchdog drains them in the outer loop.
 *
 * Backend selection: exactly one safety_events TU is linked at build time
 * (enabled = SPSC ring + SeqLock-protected latched state, noop = stub
 * that drops every event). Selection is compile-time; the resulting
 * runtime behaviour is fixed for the lifetime of the binary.
 *
 * Concurrency:
 *  - Single producer (the inner loop) calls publish().
 *  - Single consumer (the outer loop / watchdog) drains with pop_event()
 *    and reads latched state with get_state().
 *  - Backend implementations live under src/loop/common/safety/.
 *
 * Hot path: publish() runs from the inner-loop tick whenever a safety
 * event fires. The enabled backend is wait-free for a non-full queue;
 * on overflow the newest event is dropped to keep the producer wait-free.
 *
 * [placeholder-version: api_safety_events.hpp v2]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::loop::common::safety::api {

    using base::u8;

    // Compile-time capacity hint for the enabled backend's ring buffer.
    // Backends may choose to ignore this, but Core policy expects a
    // bounded queue. Override at build time with -D... if the default
    // does not fit the target's memory or event-rate budget.
#ifndef INF_ESC_SAFETY_EVENT_QUEUE_CAPACITY
#define INF_ESC_SAFETY_EVENT_QUEUE_CAPACITY 64
#endif

    // Reports whether the linked backend records events (1) or drops them
    // silently (0). The value is fixed for the binary because backend
    // selection happens at compile time, but the lookup itself is a
    // regular runtime function call — call it once at startup and cache
    // the result if the caller is on a hot path.
    u8 events_enabled() noexcept;

} // namespace inf_esc_core::loop::common::safety::api
