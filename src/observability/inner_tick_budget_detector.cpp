/*
 * @file inner_tick_budget_detector.cpp
 *
 * Implementation of the inner-tick budget overrun detector (R2).
 *
 * Single-producer (inner loop) writer; single-consumer (outer loop)
 * reader. State is held in an anonymous-namespace global; the per-tick
 * record path performs at most four u32 stores + one branch under the
 * common no-miss case.
 *
 * The window-miss counter uses a small ring of u8 flags (one slot per
 * tick) so we can subtract the slot we are overwriting. This keeps the
 * counter exact without scanning the entire window every tick.
 *
 * [placeholder-version: inner_tick_budget_detector.cpp v1]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/observability/api_inner_tick_budget.hpp>

#include <cstring>

namespace api = inf_esc_core::observability::inner_tick_budget::api;
namespace base = inf_esc_core::base;

#ifndef INF_ESC_INNER_TICK_BUDGET_WINDOW
#define INF_ESC_INNER_TICK_BUDGET_WINDOW 1024u
#endif

namespace {

constexpr base::u32 kRingMaxBytes = INF_ESC_INNER_TICK_BUDGET_WINDOW;

api::DetectorState g_state{};
base::u8           g_miss_ring[kRingMaxBytes]{};
base::u32          g_ring_cursor{0};

// Default debugger reader: 0 on host, can be replaced by the target
// reset handler with a real SCB.DHCSR reader.
base::u8 default_debugger_reader() noexcept { return 0u; }

api::DebuggerReader g_debugger_reader = &default_debugger_reader;

inline base::u32 effective_window() noexcept {
    const base::u32 w = g_state.window_size;
    return (w == 0u || w > kRingMaxBytes) ? kRingMaxBytes : w;
}

}  // namespace

extern "C" void inf_esc_core_inner_tick_budget_init(
    const api::InitConfig* cfg) noexcept {
    std::memset(&g_state, 0, sizeof(g_state));
    std::memset(g_miss_ring, 0, sizeof(g_miss_ring));
    g_ring_cursor = 0u;

    if (cfg != nullptr) {
        g_state.budget_cycles            = cfg->budget_cycles;
        g_state.window_size              = (cfg->window_size != 0u)
                                         ? cfg->window_size
                                         : api::kDefaultWindowSize;
        g_state.rate_warning_threshold   = (cfg->rate_warning_threshold != 0u)
                                         ? cfg->rate_warning_threshold
                                         : api::kDefaultRateWarningThreshold;
        g_state.rate_critical_threshold  = (cfg->rate_critical_threshold != 0u)
                                         ? cfg->rate_critical_threshold
                                         : api::kDefaultRateCriticalThreshold;
        g_state.consecutive_alarm_limit  = (cfg->consecutive_alarm_limit != 0u)
                                         ? cfg->consecutive_alarm_limit
                                         : api::kDefaultConsecutiveAlarmLimit;
    } else {
        g_state.window_size             = api::kDefaultWindowSize;
        g_state.rate_warning_threshold  = api::kDefaultRateWarningThreshold;
        g_state.rate_critical_threshold = api::kDefaultRateCriticalThreshold;
        g_state.consecutive_alarm_limit = api::kDefaultConsecutiveAlarmLimit;
    }
}

extern "C" base::u8 inf_esc_core_inner_tick_budget_record(
    base::u32 tick_cycles) noexcept {
    g_state.total_ticks += 1u;
    g_state.debugger_attached = g_debugger_reader();

    const base::u32 w = effective_window();
    const base::u8 prev = g_miss_ring[g_ring_cursor];
    const bool overrun =
        (g_state.budget_cycles != 0u) && (tick_cycles > g_state.budget_cycles);

    g_miss_ring[g_ring_cursor] = overrun ? 1u : 0u;
    g_ring_cursor = (g_ring_cursor + 1u) % w;

    if (prev != 0u && g_state.miss_count_in_window > 0u) {
        g_state.miss_count_in_window -= 1u;
    }

    if (overrun) {
        g_state.miss_count_in_window += 1u;
        g_state.total_overruns += 1u;
        g_state.consecutive_overruns += 1u;
        if (g_state.consecutive_overruns > g_state.max_consecutive_overruns) {
            g_state.max_consecutive_overruns = g_state.consecutive_overruns;
        }
    } else {
        g_state.consecutive_overruns = 0u;
    }

    base::u8 severity = api::kSeverityNone;
    if (g_state.miss_count_in_window >= g_state.rate_critical_threshold) {
        severity = api::kSeverityCritical;
    } else if (g_state.miss_count_in_window >= g_state.rate_warning_threshold) {
        severity = api::kSeverityWarning;
    }
    if (g_state.consecutive_overruns >= g_state.consecutive_alarm_limit) {
        severity = api::kSeverityCritical;
    }
    if (g_state.debugger_attached != 0u && severity == api::kSeverityCritical) {
        // Suppress critical escalation while a debugger is attached.
        severity = api::kSeverityWarning;
    }
    g_state.current_severity = severity;
    return severity;
}

extern "C" void inf_esc_core_inner_tick_budget_get_state(
    api::DetectorState* out) noexcept {
    if (out == nullptr) return;
    *out = g_state;
}

extern "C" void inf_esc_core_inner_tick_budget_install_debugger_reader(
    api::DebuggerReader reader) noexcept {
    g_debugger_reader = (reader != nullptr) ? reader : &default_debugger_reader;
}
