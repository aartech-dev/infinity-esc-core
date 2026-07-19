#pragma once
/**
 * @file api_safety.hpp
 * @brief Safety event and latch contract for the ESC pipeline (Core).
 *
 * Safety produces events into a ring buffer and maintains a latched safety
 * state. Watchdog consumes events and state in the outer loop and decides
 * logging policy.
 *
 * Concurrency model (must hold for every Core build):
 * - Single producer: the inner loop publishes events and updates the latch.
 * - Single consumer: the outer loop pops events and reads the latched state.
 * - The enabled backend uses a SeqLock-protected latch; correctness depends
 *   on the single-producer invariant. Multi-producer use breaks the latch.
 *
 * [placeholder-version: api_safety.hpp v4]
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

  // Minimal fixed-size safety event (12 bytes, 4-byte aligned for u32 fields).
  struct SafetyEvent {
    u16 code;
    Severity severity;
    EventSource source;
    u32 timestamp;
    u32 context;
  };

  // Latched safety state (12 bytes, 4-byte aligned).
  // Note on field types: `mode` is the strongly-typed enum; `last_severity`
  // is a raw u8 because it crosses the extern "C" ABI as a small integer
  // and consumers cast to Severity on the C++ side. Treat any value outside
  // the documented enum range as a contract bug from the publisher side.
  struct SafetyState {
    u32 active_faults;
    SafetyMode mode;
    u8 last_severity;
    u16 last_code;
    u32 last_timestamp;
  };

  static_assert(sizeof(SafetyEvent) == 12,
      "SafetyEvent ABI size must be exactly 12 bytes; bump rev symbol on intentional change");
  static_assert(alignof(SafetyEvent) == 4,
      "SafetyEvent must be 4-byte aligned to match wire layout");
  static_assert(sizeof(SafetyState) == 12,
      "SafetyState ABI size must be exactly 12 bytes; bump rev symbol on intentional change");
  static_assert(alignof(SafetyState) == 4,
      "SafetyState must be 4-byte aligned to match wire layout");

  // Mode/Action mapping is the identity at the u8 level; assert it so adding
  // a new SafetyMode without updating the action mapping fails compilation.
  static_assert(static_cast<u8>(SafetyMode::ok)     == static_cast<u8>(SafetyAction::allow),
      "SafetyMode::ok must map to SafetyAction::allow at the u8 ABI level");
  static_assert(static_cast<u8>(SafetyMode::derate) == static_cast<u8>(SafetyAction::derate),
      "SafetyMode::derate must map to SafetyAction::derate at the u8 ABI level");
  static_assert(static_cast<u8>(SafetyMode::cutoff) == static_cast<u8>(SafetyAction::cutoff),
      "SafetyMode::cutoff must map to SafetyAction::cutoff at the u8 ABI level");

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

    // Host-link interlock request gate. An update/tune request (e.g. the outer
    // loop's runtime-tuning apply) calls this with active=1 BEFORE honoring the
    // request; the host-link detector then forces the motor to a safe stop on
    // the next inner tick, so the motor is coasting before any update/tune
    // takes effect. active=0 re-arms (clears the request half; a live board
    // host-link probe still keeps the motor stopped while present).
    void inf_esc_core_safety_set_host_link_active(u8 active) noexcept;

    } // extern "C"

  } // namespace detail

  inline void init() noexcept {
    // Linker-pinned revision gate: invoking the noexcept no-op symbol forces
    // the rev_1 symbol to be required at link time even with aggressive
    // LTO/DCE; a missing or mismatched safety backend fails to link instead
    // of UB at runtime.
    detail::inf_esc_core_safety_api_rev_1();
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
