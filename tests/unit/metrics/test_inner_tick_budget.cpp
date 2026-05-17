/*
 * @file test_inner_tick_budget.cpp
 *
 * 25 numbered assertions covering the inner-tick budget detector:
 *   1-5   init + idle baseline
 *   6-10  single-overrun + recovery
 *   11-15 consecutive-overrun escalation
 *   16-20 rate-window warning / critical
 *   21-25 debugger suppression + state snapshot
 *
 * Build: linked against inner_tick_budget_detector.cpp; no other Core
 * dependencies are pulled in. Pure host-side.
 *
 * [placeholder-version: test_inner_tick_budget.cpp v1]
 */

#include <inf_esc_core/observability/api_inner_tick_budget.hpp>

#include <cstdio>
#include <cstdlib>

namespace api = inf_esc_core::observability::inner_tick_budget::api;

namespace {
int g_failed = 0;
int g_passed = 0;
inf_esc_core::base::u8 g_dbg = 0;
inf_esc_core::base::u8 dbg_reader() noexcept { return g_dbg; }

#define ASSERT_EQ(num, expr, expected) do {                            \
    auto _v = (expr);                                                  \
    auto _e = (expected);                                              \
    if (_v != _e) {                                                    \
        std::fprintf(stderr,                                           \
            "[%02d] FAIL  %s = %lld  expected %lld\n",                 \
            (num), #expr, (long long)_v, (long long)_e);               \
        ++g_failed;                                                    \
    } else {                                                           \
        std::printf("[%02d] OK  %s = %lld\n",                          \
            (num), #expr, (long long)_v);                              \
        ++g_passed;                                                    \
    }                                                                  \
} while (0)

api::InitConfig make_cfg(inf_esc_core::base::u32 budget) {
    api::InitConfig c{};
    c.budget_cycles = budget;
    c.window_size = 8u;                          // small window keeps tests fast
    c.rate_warning_threshold  = 3u;              // 3 misses in 8 -> warning
    c.rate_critical_threshold = 5u;              // 5 misses in 8 -> critical
    c.consecutive_alarm_limit = 3u;              // 3 in a row -> critical
    return c;
}

api::DetectorState snap() {
    api::DetectorState s{};
    inf_esc_core_inner_tick_budget_get_state(&s);
    return s;
}

}  // namespace

int main() {
    inf_esc_core_inner_tick_budget_install_debugger_reader(&dbg_reader);
    g_dbg = 0;

    // ---- 1-5: init + idle baseline ----------------------------------
    auto cfg = make_cfg(/*budget*/ 1000u);
    inf_esc_core_inner_tick_budget_init(&cfg);
    auto s = snap();
    ASSERT_EQ(1, s.budget_cycles, 1000u);
    ASSERT_EQ(2, s.window_size, 8u);
    ASSERT_EQ(3, s.consecutive_alarm_limit, 3u);
    ASSERT_EQ(4, s.total_ticks, 0u);
    ASSERT_EQ(5, s.current_severity, api::kSeverityNone);

    // ---- 6-10: single overrun + recovery ----------------------------
    // First tick under budget -> no alarm.
    inf_esc_core_inner_tick_budget_record(500u);
    s = snap();
    ASSERT_EQ(6, s.current_severity, api::kSeverityNone);
    ASSERT_EQ(7, s.miss_count_in_window, 0u);

    // One overrun -> miss_count==1, severity still none.
    inf_esc_core_inner_tick_budget_record(2000u);
    s = snap();
    ASSERT_EQ(8, s.miss_count_in_window, 1u);
    ASSERT_EQ(9, s.consecutive_overruns, 1u);
    ASSERT_EQ(10, s.current_severity, api::kSeverityNone);

    // ---- 11-15: consecutive escalation ------------------------------
    inf_esc_core_inner_tick_budget_record(2000u);   // 2 in a row
    s = snap();
    ASSERT_EQ(11, s.consecutive_overruns, 2u);
    inf_esc_core_inner_tick_budget_record(2000u);   // 3 in a row -> critical
    s = snap();
    ASSERT_EQ(12, s.consecutive_overruns, 3u);
    ASSERT_EQ(13, s.current_severity, api::kSeverityCritical);
    inf_esc_core_inner_tick_budget_record(500u);    // recovery
    s = snap();
    ASSERT_EQ(14, s.consecutive_overruns, 0u);
    ASSERT_EQ(15, s.max_consecutive_overruns, 3u);

    // ---- 16-20: rate-window warning / critical ----------------------
    inf_esc_core_inner_tick_budget_init(&cfg);
    // Pattern: miss,ok,miss,ok,miss,ok,ok,ok over an 8-tick window.
    // 3 misses -> warning, but no consecutive escalation.
    inf_esc_core_inner_tick_budget_record(2000u);   // miss
    inf_esc_core_inner_tick_budget_record(500u);    // ok
    inf_esc_core_inner_tick_budget_record(2000u);   // miss
    inf_esc_core_inner_tick_budget_record(500u);    // ok
    inf_esc_core_inner_tick_budget_record(2000u);   // miss
    s = snap();
    ASSERT_EQ(16, s.miss_count_in_window, 3u);
    ASSERT_EQ(17, s.current_severity, api::kSeverityWarning);
    ASSERT_EQ(18, s.consecutive_overruns, 1u);
    // Push 2 more misses -> 5/8 -> critical band.
    inf_esc_core_inner_tick_budget_record(500u);
    inf_esc_core_inner_tick_budget_record(2000u);
    inf_esc_core_inner_tick_budget_record(2000u);
    s = snap();
    ASSERT_EQ(19, s.miss_count_in_window, 5u);
    ASSERT_EQ(20, s.current_severity, api::kSeverityCritical);

    // ---- 21-25: debugger suppression + state snapshot ---------------
    inf_esc_core_inner_tick_budget_init(&cfg);
    g_dbg = 1;
    inf_esc_core_inner_tick_budget_record(2000u);   // miss 1
    inf_esc_core_inner_tick_budget_record(2000u);   // miss 2
    inf_esc_core_inner_tick_budget_record(2000u);   // miss 3 -> would be critical
    s = snap();
    ASSERT_EQ(21, s.debugger_attached, 1u);
    ASSERT_EQ(22, s.current_severity, api::kSeverityWarning); // suppressed
    ASSERT_EQ(23, s.consecutive_overruns, 3u);
    // total_overruns is monotonic across debugger state.
    ASSERT_EQ(24, s.total_overruns, 3u);
    // Snapshot copies all of state into the supplied struct.
    api::DetectorState copy{};
    inf_esc_core_inner_tick_budget_get_state(&copy);
    ASSERT_EQ(25, copy.window_size, s.window_size);

    std::printf("\nINNER_TICK_BUDGET: %d passed, %d failed\n", g_passed, g_failed);
    return (g_failed == 0) ? 0 : 1;
}
