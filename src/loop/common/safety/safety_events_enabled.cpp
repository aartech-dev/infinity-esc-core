/**
 * @file safety_events_enabled.cpp
 * @brief Enabled safety implementation with ring buffer (Core).
 *
 * Bounded SPSC ring buffer + SeqLock-protected latched state. Non-blocking;
 * on overflow the newest event is dropped.
 *
 * Concurrency model:
 * - Single producer (inner loop) calls publish() and updates the latch.
 * - Single consumer (outer loop) calls pop_event() and get_state().
 * - The SeqLock-style version counter is owned by the single producer; the
 *   raw `next = g_state` read inside update_latch is safe because the
 *   producer cannot race itself.
 *
 * Toolchain: requires GCC/Clang __atomic_* builtins. Other toolchains must
 * supply their own backend TU (the Core no-stdlib policy forbids pulling in
 * `<atomic>` as a fallback).
 *
 * [placeholder-version: safety_events_enabled.cpp v7]
 */

#define INF_ESC_LOG_SOURCE_ID 0x0800u /* kSourceEngineSafetyAdapter mirror */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/init_registry/api_init_registry.hpp>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/loop/common/safety/api_safety_events.hpp>
#include <inf_esc_core/loop/common/safety/safety_detectors.hpp>
#include <inf_esc_core/observability/api_log.hpp>

#if !defined(__GNUC__) && !defined(__clang__)
#error "safety_events_enabled.cpp requires GCC or Clang __atomic_* builtins; no <atomic> fallback is allowed in Core."
#endif

namespace base = inf_esc_core::base;
namespace safety_api = inf_esc_core::loop::common::safety::api;

namespace {

  static constexpr base::u16 kCapacity =
      static_cast<base::u16>(INF_ESC_SAFETY_EVENT_QUEUE_CAPACITY);

  static safety_api::SafetyEvent g_events[kCapacity]{};

  static base::u16 g_head = 0;
  static base::u16 g_tail = 0;

  static inline base::u16 load_head() noexcept {
    return __atomic_load_n(&g_head, __ATOMIC_ACQUIRE);
  }

  static inline base::u16 load_tail() noexcept {
    return __atomic_load_n(&g_tail, __ATOMIC_ACQUIRE);
  }

  static inline void store_head(base::u16 v) noexcept {
    __atomic_store_n(&g_head, v, __ATOMIC_RELEASE);
  }

  static inline void store_tail(base::u16 v) noexcept {
    __atomic_store_n(&g_tail, v, __ATOMIC_RELEASE);
  }

  static base::u32 g_state_version = 0;

  static inline base::u32 load_state_version() noexcept {
    return __atomic_load_n(&g_state_version, __ATOMIC_ACQUIRE);
  }

  static inline void store_state_version(base::u32 v) noexcept {
    __atomic_store_n(&g_state_version, v, __ATOMIC_RELEASE);
  }

  // Single-producer SeqLock helpers. Read-modify-write is safe without
  // atomic_fetch_add because only the single inner-loop producer mutates
  // g_state_version.
  static inline void begin_state_write() noexcept {
    const base::u32 v = __atomic_load_n(&g_state_version, __ATOMIC_RELAXED);
    __atomic_store_n(&g_state_version, static_cast<base::u32>(v + 1u), __ATOMIC_RELEASE);
  }

  static inline void end_state_write() noexcept {
    const base::u32 v = __atomic_load_n(&g_state_version, __ATOMIC_RELAXED);
    __atomic_store_n(&g_state_version, static_cast<base::u32>(v + 1u), __ATOMIC_RELEASE);
  }

  static safety_api::SafetyState g_state{};

  static inline base::u16 next_index(base::u16 v) noexcept {
    const base::u16 n = static_cast<base::u16>(v + 1u);
    return static_cast<base::u16>((n >= kCapacity) ? 0u : n);
  }

  static inline base::u8 severity_to_u8(safety_api::Severity s) noexcept {
    return static_cast<base::u8>(s);
  }

  static inline void copy_state(safety_api::SafetyState& out) noexcept {
    while (true) {
      const base::u32 v1 = load_state_version();
      if ((v1 & 1u) != 0u) {
        continue;
      }
      out = g_state;
      const base::u32 v2 = load_state_version();
      if (v1 == v2) {
        return;
      }
    }
  }

  static inline void write_state(const safety_api::SafetyState& in) noexcept {
    begin_state_write();
    g_state = in;
    end_state_write();
  }

  // SeqLock writer: snapshot g_state, mutate locally, then publish under the
  // odd-version window. The raw `next = g_state` read is correct because the
  // single producer is the only writer; no concurrent writer can corrupt
  // g_state mid-snapshot.
  static inline void update_latch(const safety_api::SafetyEvent& e) noexcept {
    safety_api::SafetyState next = g_state;
    next.last_code = e.code;
    next.last_severity = severity_to_u8(e.severity);
    next.last_timestamp = e.timestamp;

    if (e.severity == safety_api::Severity::fatal) {
      next.mode = safety_api::SafetyMode::cutoff;
    } else if (e.severity == safety_api::Severity::critical) {
      if (next.mode != safety_api::SafetyMode::cutoff) {
        next.mode = safety_api::SafetyMode::derate;
      }
    }

    write_state(next);
  }

  static inline safety_api::SafetyAction mode_to_action(safety_api::SafetyMode m) noexcept {
    if (m == safety_api::SafetyMode::cutoff) {
      return safety_api::SafetyAction::cutoff;
    }
    if (m == safety_api::SafetyMode::derate) {
      return safety_api::SafetyAction::derate;
    }
    return safety_api::SafetyAction::allow;
  }

} // namespace

namespace inf_esc_core::loop::common::safety::api {

  base::u8 events_enabled() noexcept {
    return 1;
  }

} // namespace inf_esc_core::loop::common::safety::api

extern "C" {

void inf_esc_core_safety_api_rev_1() noexcept {}

void inf_esc_core_safety_init() noexcept {
  store_head(0);
  store_tail(0);
  store_state_version(0);

  safety_api::SafetyState init_state{};
  init_state.active_faults = 0;
  init_state.mode = safety_api::SafetyMode::ok;
  init_state.last_severity = static_cast<base::u8>(safety_api::Severity::info);
  init_state.last_code = 0;
  init_state.last_timestamp = 0;
  write_state(init_state);

  // Reset shared detector debounce counters and pin the platform faults rev
  // symbol once. Skipping this would let stale debounce state leak across
  // re-init (recovery / tests) and produce false-positive events on the
  // first post-init tick.
  inf_esc_core::loop::common::safety::detector_reset();
}

void inf_esc_core_safety_publish(
    const inf_esc_core::loop::common::safety::api::SafetyEvent* event) noexcept {
  if (!event) {
    return;
  }

  const base::u16 head = load_head();
  const base::u16 next = next_index(head);

  if (next == load_tail()) {
    // Full: drop newest event.
    return;
  }

  g_events[head] = *event;
  store_head(next);

  update_latch(*event);

  // Mirror the event to the unified observability ring on the EVENT
  // lane. Severity maps directly into the PSR-3 level band so the CLI
  // dump renders critical / warning consistently with the legacy
  // SafetyEvent latch. Production race builds with
  // log:compile_fatal_only compile this away at every call site below
  // FATAL. INF_ESC_LOG is lock-free; per ADR 0008 the EVENT lane is
  // protected by a reserved-slot quota so TRACE flood cannot evict it.
  //
  // INF_ESC_LOG's runtime level must be a compile-time constant — the
  // macro evaluates it through `if constexpr`. A dynamic local variable
  // breaks the compile-time ceiling check that strips log calls below
  // the build's level cap. Branch on severity here and emit through
  // four parallel macro invocations so each invocation carries a
  // constant level.
  switch (event->severity) {
    case inf_esc_core::loop::common::safety::api::Severity::info:
      INF_ESC_LOG(inf_esc_core::observability::api::kLevelInfo,
                  inf_esc_core::observability::api::kLaneEvent,
                  event, sizeof(*event));
      break;
    case inf_esc_core::loop::common::safety::api::Severity::warning:
      INF_ESC_LOG(inf_esc_core::observability::api::kLevelWarning,
                  inf_esc_core::observability::api::kLaneEvent,
                  event, sizeof(*event));
      break;
    case inf_esc_core::loop::common::safety::api::Severity::critical:
      INF_ESC_LOG(inf_esc_core::observability::api::kLevelCritical,
                  inf_esc_core::observability::api::kLaneEvent,
                  event, sizeof(*event));
      break;
    case inf_esc_core::loop::common::safety::api::Severity::fatal:
      INF_ESC_LOG(inf_esc_core::observability::api::kLevelFatal,
                  inf_esc_core::observability::api::kLaneEvent,
                  event, sizeof(*event));
      break;
    default:
      INF_ESC_LOG(inf_esc_core::observability::api::kLevelInfo,
                  inf_esc_core::observability::api::kLaneEvent,
                  event, sizeof(*event));
      break;
  }
}

base::u8 inf_esc_core_safety_pop_event(
    inf_esc_core::loop::common::safety::api::SafetyEvent* out_event) noexcept {
  if (!out_event) {
    return 0;
  }

  const base::u16 tail = load_tail();
  if (tail == load_head()) {
    return 0;
  }

  *out_event = g_events[tail];
  store_tail(next_index(tail));
  return 1;
}

void inf_esc_core_safety_get_state(
    inf_esc_core::loop::common::safety::api::SafetyState* out_state) noexcept {
  if (!out_state) {
    return;
  }
  copy_state(*out_state);
}

base::u8 inf_esc_core_safety_inner_action() noexcept {
  safety_api::SafetyState state{};
  copy_state(state);
  return static_cast<base::u8>(mode_to_action(state.mode));
}

void inf_esc_core_safety_inner_commit(base::u8 /*applied_action*/) noexcept {
  // Optional: accumulate counters, timing, etc. Keep it minimal.
}

} // extern "C"

namespace {
// v2.1.0 Phase 3.B registry wrapper.
::inf_esc_core::init_registry::InitStatus
safety_events_enabled_init_v2() noexcept {
    inf_esc_core_safety_init();
    return ::inf_esc_core::init_registry::InitStatus::kOk;
}
}  // namespace

INF_ESC_REGISTER_INIT_V2(
    safety_events_enabled,
    &safety_events_enabled_init_v2,
    nullptr,
    ::inf_esc_core::init_registry::EntryKind::kCoreInit,
    0u);
