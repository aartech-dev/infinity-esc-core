/*
 * @file safety_events_enabled.cpp
 * @brief Enabled safety implementation with ring buffer (Core).
 *
 * This implementation stores events in a bounded ring buffer and maintains a latched state.
 *
 * Assumptions:
 * - Single producer (inner loop) and single consumer (outer loop).
 * - Non-blocking. On overflow, the new event is dropped.
 *
 * [placeholder-version: safety_events_enabled.cpp v1]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/loop/common/safety/api_safety_events.hpp>

namespace {

  using u8 = inf_esc_core::base::u8;
  using u16 = inf_esc_core::base::u16;
  using u32 = inf_esc_core::base::u32;

  using SafetyEvent = inf_esc_core::loop::common::safety::api::SafetyEvent;
  using SafetyState = inf_esc_core::loop::common::safety::api::SafetyState;
  using SafetyMode = inf_esc_core::loop::common::safety::api::SafetyMode;
  using Severity = inf_esc_core::loop::common::safety::api::Severity;
  using SafetyAction = inf_esc_core::loop::common::safety::api::SafetyAction;

  static constexpr u16 kCapacity = static_cast<u16>(INF_ESC_SAFETY_EVENT_QUEUE_CAPACITY);

  static SafetyEvent g_events[kCapacity]{};
  static volatile u16 g_head = 0;
  static volatile u16 g_tail = 0;

  static SafetyState g_state{};

  static inline u16 next_index(u16 v) noexcept {
    const u16 n = static_cast<u16>(v + 1u);
    return static_cast<u16>((n >= kCapacity) ? 0u : n);
  }

  static inline u8 severity_to_u8(Severity s) noexcept {
    return static_cast<u8>(s);
  }

  static inline void update_latch(const SafetyEvent& e) noexcept {
    g_state.last_code = e.code;
    g_state.last_severity = severity_to_u8(e.severity);
    g_state.last_timestamp = e.timestamp;

    if (e.severity == Severity::fatal) {
      g_state.mode = SafetyMode::cutoff;
    } else if (e.severity == Severity::critical) {
      if (g_state.mode != SafetyMode::cutoff) {
        g_state.mode = SafetyMode::derate;
      }
    }
  }

  static inline SafetyAction mode_to_action(SafetyMode m) noexcept {
    if (m == SafetyMode::cutoff) {
      return SafetyAction::cutoff;
    }
    if (m == SafetyMode::derate) {
      return SafetyAction::derate;
    }
    return SafetyAction::allow;
  }

} // namespace

namespace inf_esc_core::loop::common::safety::api {

  u8 events_enabled() noexcept {
    return 1;
  }

} // namespace inf_esc_core::loop::common::safety::api

extern "C" {

void inf_esc_core_safety_api_rev_1() noexcept {}

void inf_esc_core_safety_init() noexcept {
  g_head = 0;
  g_tail = 0;

  g_state.active_faults = 0;
  g_state.mode = inf_esc_core::loop::common::safety::api::SafetyMode::ok;
  g_state.last_severity = static_cast<inf_esc_core::base::u8>(inf_esc_core::loop::common::safety::api::Severity::info);
  g_state.last_code = 0;
  g_state.last_timestamp = 0;
}

void inf_esc_core_safety_publish(const SafetyEvent* event) noexcept {
  if (!event) {
    return;
  }

  const u16 head = static_cast<u16>(g_head);
  const u16 next = next_index(head);

  if (next == static_cast<u16>(g_tail)) {
    // Full: drop newest event.
    return;
  }

  g_events[head] = *event;
  g_head = next;

  update_latch(*event);
}

u8 inf_esc_core_safety_pop_event(SafetyEvent* out_event) noexcept {
  if (!out_event) {
    return 0;
  }

  const u16 tail = static_cast<u16>(g_tail);
  if (tail == static_cast<u16>(g_head)) {
    return 0;
  }

  *out_event = g_events[tail];
  g_tail = next_index(tail);
  return 1;
}

void inf_esc_core_safety_get_state(SafetyState* out_state) noexcept {
  if (!out_state) {
    return;
  }
  *out_state = g_state;
}

u8 inf_esc_core_safety_inner_action() noexcept {
  return static_cast<u8>(mode_to_action(g_state.mode));
}

void inf_esc_core_safety_inner_commit(u8 /*applied_action*/) noexcept {
  // Optional: accumulate counters, timing, etc. Keep it minimal.
}

} // extern "C"
