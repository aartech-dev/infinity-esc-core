#pragma once
/*
 * @file api_safety.hpp
 * @brief Safety event and latch contract for the ESC pipeline (Core).
 *
 * Safety produces events into a ring buffer and maintains a latched safety state.
 * Watchdog consumes events and state in the outer loop and decides logging policy.
 *
 * [placeholder-version: api_safety.hpp v3]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::loop::common::safety::api {

  using base::u8;
  using base::u16;
  using base::u32;

  // Severity levels for events.
  enum class Severity : u8 {
    info     = 0,
    warning  = 1,
    critical = 2,
    fatal    = 3
  };

  // Sources of safety events.
  enum class EventSource : u8 {
    system  = 0,
    motor   = 1,
    adc     = 2,
    input   = 3,
    sensors = 4
  };

  // High-level safety mode (latched state).
  enum class SafetyMode : u8 {
    ok     = 0,
    derate = 1,
    cutoff = 2
  };

  // Action for inner loop to apply.
  enum class SafetyAction : u8 {
    allow  = 0, // Continue normally
    derate = 1, // Reduce output
    cutoff = 2  // Immediate cutoff
  };

  // Minimal fixed-size safety event (12 bytes).
  struct SafetyEvent {
    u16 code;
    Severity severity;
    EventSource source;
    u32 timestamp;
    u32 context;
  };

  // Latched safety state (12 bytes).
  struct SafetyState {
    u32 active_faults;
    SafetyMode mode;
    u8 last_severity;
    u16 last_code;
    u32 last_timestamp;
  };

  namespace detail {

    extern "C" {

    // Link-time revision gate.
    void inf_esc_core_safety_api_rev_1() noexcept;

    // Lifecycle.
    void inf_esc_core_safety_init() noexcept;

    // Inner loop: publish an event (non-blocking).
    void inf_esc_core_safety_publish(const SafetyEvent* event) noexcept;

    // Outer loop: pop next event. Returns 1 if an event was popped, 0 otherwise.
    u8 inf_esc_core_safety_pop_event(SafetyEvent* out_event) noexcept;

    // Outer loop: read the latched state.
    void inf_esc_core_safety_get_state(SafetyState* out_state) noexcept;

    // Inner loop: query what action should be applied right now based on latch.
    u8 inf_esc_core_safety_inner_action() noexcept;

    // Inner loop: notify safety that an action was applied (optional accounting).
    void inf_esc_core_safety_inner_commit(u8 applied_action) noexcept;

    } // extern "C"

  } // namespace detail

  inline void init() noexcept {
    void (*volatile rev)() noexcept = &detail::inf_esc_core_safety_api_rev_1;
    (void)rev;
    detail::inf_esc_core_safety_init();
  }

  inline void publish(const SafetyEvent& e) noexcept {
    detail::inf_esc_core_safety_publish(&e);
  }

  inline void publish_event(
      u16 code,
      Severity severity,
      EventSource source,
      u32 timestamp,
      u32 context) noexcept {

    SafetyEvent e{};
    e.code = code;
    e.severity = severity;
    e.source = source;
    e.timestamp = timestamp;
    e.context = context;
    detail::inf_esc_core_safety_publish(&e);
  }

  inline u8 pop_event(SafetyEvent& out) noexcept {
    return detail::inf_esc_core_safety_pop_event(&out);
  }

  inline void get_state(SafetyState& out) noexcept {
    detail::inf_esc_core_safety_get_state(&out);
  }

  inline SafetyAction inner_action() noexcept {
    return static_cast<SafetyAction>(detail::inf_esc_core_safety_inner_action());
  }

  inline void inner_commit(SafetyAction applied) noexcept {
    detail::inf_esc_core_safety_inner_commit(static_cast<u8>(applied));
  }

} // namespace inf_esc_core::loop::common::safety::api
