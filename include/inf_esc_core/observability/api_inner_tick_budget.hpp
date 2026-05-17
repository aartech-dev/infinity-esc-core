#pragma once
/**
 * @file api_inner_tick_budget.hpp
 * @brief Inner-tick budget overrun detector (R2).
 *
 * Watches per-tick cycle counts coming out of TickPhaseMetrics and
 * raises an alarm when the inner loop misses its WCET deadline. Two
 * complementary detectors run in parallel:
 *
 *   1. **Consecutive overruns** — N misses in a row trip a hard
 *      alarm. Catches sustained budget breaks (e.g. a stuck DMA channel).
 *   2. **Rate window** — count of misses inside a sliding window of
 *      W ticks. A `rate_warning_threshold` (e.g. 5/1024) signals
 *      jitter; `rate_critical_threshold` (e.g. 10/1024) escalates.
 *      Catches intermittent miss patterns that never reach two-in-a-row.
 *
 * Overrun semantics on a miss are board-side: every consumer publishes
 * exactly one `overrun:*` capability atom (skip_sample, stale_data,
 * or truncate_emit_fault) which the cmake bridge wires into the
 * compile so the firmware response is explicit.
 *
 * Debugger-attached suppression: the detector reads SCB->DHCSR; when
 * CoreDebug_DHCSR_C_DEBUGEN is set, single-step halts won't latch a
 * critical event. The reader is swappable for host tests.
 *
 * [placeholder-version: api_inner_tick_budget.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::observability::inner_tick_budget::api {

using base::u8;
using base::u16;
using base::u32;

/**
 * @brief Per-tick detector state. Updated by the inner loop, read by
 *        the outer loop / safety adapter.
 */
struct DetectorState {
    u32 budget_cycles;              ///< WCET budget per tick (board: clock / tick_rate)
    u32 consecutive_overruns;       ///< current consecutive miss streak
    u32 max_consecutive_overruns;   ///< peak streak observed
    u32 miss_count_in_window;       ///< misses inside the active window
    u32 window_size;                ///< window length in ticks (defaults to 1024)
    u32 rate_warning_threshold;     ///< miss-count -> warning band
    u32 rate_critical_threshold;    ///< miss-count -> critical band
    u32 total_ticks;                ///< monotonic tick counter (mod 2^32)
    u32 total_overruns;             ///< monotonic miss counter (mod 2^32)
    u8  consecutive_alarm_limit;    ///< N misses in a row -> hard alarm
    u8  debugger_attached;          ///< 1 when SCB.DHCSR.C_DEBUGEN is set
    u8  current_severity;           ///< one of kSeverity*
    u8  reserved;                   ///< pad to u32 alignment
};

enum : u8 {
    kSeverityNone     = 0u, ///< no alarm
    kSeverityWarning  = 1u, ///< rate-band warning crossed
    kSeverityCritical = 2u, ///< rate-band critical OR consecutive-limit hit
    kSeverityFatal    = 3u, ///< reserved for future hard-fault escalation
};

/// Default window size (1024 ticks ~ 10.7 ms at 96 kHz tick rate).
constexpr u32 kDefaultWindowSize = 1024u;

/// Default consecutive-miss alarm threshold.
constexpr u8 kDefaultConsecutiveAlarmLimit = 4u;

/// Default rate thresholds: 5/1024 warning, 10/1024 critical.
constexpr u32 kDefaultRateWarningThreshold  = 5u;
constexpr u32 kDefaultRateCriticalThreshold = 10u;

/// Compile-time defaults for the detector. Overridden via init().
struct InitConfig {
    u32 budget_cycles;
    u32 window_size;
    u32 rate_warning_threshold;
    u32 rate_critical_threshold;
    u8  consecutive_alarm_limit;
    u8  reserved[3];
};

/// Swap the debugger-detect reader. Default reads SCB.DHCSR; host
/// tests pass a stub.
using DebuggerReader = u8 (*)() noexcept;

}  // namespace inf_esc_core::observability::inner_tick_budget::api

/**
 * Hard ABI surface. Functions are extern "C" so the inner-loop and
 * outer-loop call sites can link without name-mangling concerns.
 */
extern "C" {

/// Reset detector state to the supplied init config. Called once at
/// boot. Subsequent calls reset every counter.
void inf_esc_core_inner_tick_budget_init(
    const inf_esc_core::observability::inner_tick_budget::api::InitConfig* cfg
) noexcept;

/// Record the wall-clock cycles spent on the most recent inner tick.
/// Returns the severity the detector now reports. Hot path.
inf_esc_core::base::u8 inf_esc_core_inner_tick_budget_record(
    inf_esc_core::base::u32 tick_cycles) noexcept;

/// Snapshot the detector state. Cold path.
void inf_esc_core_inner_tick_budget_get_state(
    inf_esc_core::observability::inner_tick_budget::api::DetectorState* out
) noexcept;

/// Install a custom debugger-detect reader (host tests).
void inf_esc_core_inner_tick_budget_install_debugger_reader(
    inf_esc_core::observability::inner_tick_budget::api::DebuggerReader reader
) noexcept;

}  // extern "C"
