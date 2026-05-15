/*
 * @file test_metrics_minmax.cpp
 *
 * Per-tier unit test for the minmax metrics back end.
 * Verifies:
 *   - active_tier returns kTierMinmax.
 *   - record_tick_phase updates min / max / sum / hits per phase.
 *   - read_p99 returns kReadNotSupported (the minmax tier intentionally
 *     does not fabricate a percentile).
 *   - record_tick_miss advances the overrun counter and the
 *     miss_rate_per_1024 byte responds to the recent miss ring.
 *   - reset clears every counter.
 *
 * [placeholder-version: test_metrics_minmax.cpp v1]
 */

#include "../../../src/metrics/metrics_minmax.cpp"
#include <inf_esc_core/observability/api_metrics.hpp>

#include <cstdio>

namespace api = inf_esc_core::observability::metrics::api;

extern "C" {
inf_esc_core::base::u32 inf_esc_core_metrics_test_overrun_total() noexcept;
inf_esc_core::base::u32 inf_esc_core_metrics_test_phase_hits(
    inf_esc_core::base::u8) noexcept;
inf_esc_core::base::u64 inf_esc_core_metrics_test_phase_sum(
    inf_esc_core::base::u8) noexcept;
}

int main() {
    if (inf_esc_core_metrics_active_tier() != api::kTierMinmax) {
        std::fprintf(stderr, "[minmax] wrong active tier\n");
        return 1;
    }

    inf_esc_core_metrics_reset();

    // Record cycles into kPhaseControl.
    const inf_esc_core::base::u32 samples[] = {100u, 50u, 200u, 75u, 150u};
    for (auto c : samples) {
        inf_esc_core_metrics_record_tick_phase(api::kPhaseControl, c);
    }

    inf_esc_core::base::u32 mn = 0u, mx = 0u;
    if (inf_esc_core_metrics_read_minmax(api::kPhaseControl, &mn, &mx) != api::kReadOk) {
        std::fprintf(stderr, "[minmax] read_minmax failed\n");
        return 2;
    }
    if (mn != 50u || mx != 200u) {
        std::fprintf(stderr, "[minmax] min/max wrong (got %u/%u expected 50/200)\n",
                     mn, mx);
        return 3;
    }
    if (inf_esc_core_metrics_test_phase_hits(api::kPhaseControl) != 5u) {
        std::fprintf(stderr, "[minmax] hits wrong\n");
        return 4;
    }
    if (inf_esc_core_metrics_test_phase_sum(api::kPhaseControl) != 575u) {
        std::fprintf(stderr, "[minmax] sum wrong\n");
        return 5;
    }

    // P99 must be rejected as unsupported.
    inf_esc_core::base::u32 p99 = 0u;
    if (inf_esc_core_metrics_read_p99(api::kPhaseControl, &p99) != api::kReadNotSupported) {
        std::fprintf(stderr, "[minmax] read_p99 should reject as unsupported\n");
        return 6;
    }

    // record_tick_miss advances overrun counter.
    for (int i = 0; i < 7; ++i) {
        inf_esc_core_metrics_record_tick_miss();
    }
    if (inf_esc_core_metrics_test_overrun_total() != 7u) {
        std::fprintf(stderr, "[minmax] overrun counter wrong\n");
        return 7;
    }
    const auto miss_rate = inf_esc_core_metrics_miss_rate_per_1024();
    if (miss_rate < 7u) {
        std::fprintf(stderr, "[minmax] miss_rate_per_1024 should reflect the 7 misses (got %u)\n",
                     miss_rate);
        return 8;
    }

    // Reset clears state.
    inf_esc_core_metrics_reset();
    inf_esc_core_metrics_read_minmax(api::kPhaseControl, &mn, &mx);
    if (mn != 0u || mx != 0u) {
        std::fprintf(stderr, "[minmax] reset did not clear (got %u/%u)\n", mn, mx);
        return 9;
    }
    if (inf_esc_core_metrics_miss_rate_per_1024() != 0u) {
        std::fprintf(stderr, "[minmax] reset did not clear miss-rate ring\n");
        return 10;
    }

    std::fprintf(stderr,
        "[minmax] OK (active tier %u, samples per phase recorded, P99 rejected, "
        "miss_rate_per_1024 = %u, reset clears state)\n",
        inf_esc_core_metrics_active_tier(), miss_rate);
    return 0;
}
