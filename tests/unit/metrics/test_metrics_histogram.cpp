/*
 * @file test_metrics_histogram.cpp
 *
 * Per-tier unit test for the HDR-histogram metrics back end.
 * Verifies:
 *   - active_tier returns kTierHistogram.
 *   - record_tick_phase populates buckets according to the log2 rule.
 *   - read_p99 returns kReadOk and reports a cycle estimate >= the
 *     true 99th percentile of the input distribution.
 *   - read_minmax surfaces the lowest and highest occupied buckets.
 *   - record_tick_miss advances overrun + miss-rate ring.
 *
 * [placeholder-version: test_metrics_histogram.cpp v1]
 */

#include "../../../src/metrics/metrics_histogram.cpp"
#include <inf_esc_core/observability/api_metrics.hpp>

#include <cstdio>

namespace api = inf_esc_core::observability::metrics::api;

extern "C" {
inf_esc_core::base::u32 inf_esc_core_metrics_test_overrun_total() noexcept;
inf_esc_core::base::u32 inf_esc_core_metrics_test_bucket_hits(
    inf_esc_core::base::u8 phase_id,
    inf_esc_core::base::u8 bucket) noexcept;
}

int main() {
    if (inf_esc_core_metrics_active_tier() != api::kTierHistogram) {
        std::fprintf(stderr, "[hist] wrong active tier\n");
        return 1;
    }

    inf_esc_core_metrics_reset();

    // Push 100 samples whose log2 lands in known buckets.
    //   60 samples ~ 100 cycles (log2=6 -> bucket 6)
    //   30 samples ~ 1000 cycles (log2~9 -> bucket 9)
    //   10 samples ~ 100_000 cycles (log2~16 -> bucket 16)
    for (int i = 0; i < 60; ++i) {
        inf_esc_core_metrics_record_tick_phase(api::kPhaseObserver, 100u);
    }
    for (int i = 0; i < 30; ++i) {
        inf_esc_core_metrics_record_tick_phase(api::kPhaseObserver, 1000u);
    }
    for (int i = 0; i < 10; ++i) {
        inf_esc_core_metrics_record_tick_phase(api::kPhaseObserver, 100000u);
    }

    if (inf_esc_core_metrics_test_bucket_hits(api::kPhaseObserver, 6) != 60u) {
        std::fprintf(stderr, "[hist] bucket 6 hits != 60 (got %u)\n",
                     inf_esc_core_metrics_test_bucket_hits(api::kPhaseObserver, 6));
        return 2;
    }
    if (inf_esc_core_metrics_test_bucket_hits(api::kPhaseObserver, 9) != 30u) {
        std::fprintf(stderr, "[hist] bucket 9 hits != 30\n");
        return 3;
    }
    if (inf_esc_core_metrics_test_bucket_hits(api::kPhaseObserver, 16) != 10u) {
        std::fprintf(stderr, "[hist] bucket 16 hits != 10\n");
        return 4;
    }

    // P99 should pick the bucket whose cumulative count from the top
    // crosses 1 % threshold (1 sample). Total=100, threshold=99.
    // Bucket 16 has 10 samples — cumulative >= 99 once we reach
    // bucket 6 (60+30+10=100), so P99 lands in bucket 16 (upper edge
    // = 2^17 - 1 = 131071).
    inf_esc_core::base::u32 p99 = 0u;
    if (inf_esc_core_metrics_read_p99(api::kPhaseObserver, &p99) != api::kReadOk) {
        std::fprintf(stderr, "[hist] P99 read failed\n");
        return 5;
    }
    // The histogram answers a CONSERVATIVE upper bound, so P99 should
    // be at least the upper edge of bucket 16 (>= 131071).
    if (p99 < 131071u) {
        std::fprintf(stderr, "[hist] P99 too small (got %u)\n", p99);
        return 6;
    }

    inf_esc_core::base::u32 mn = 0u, mx = 0u;
    inf_esc_core_metrics_read_minmax(api::kPhaseObserver, &mn, &mx);
    if (mn == 0u || mx < mn) {
        std::fprintf(stderr, "[hist] minmax wrong (%u..%u)\n", mn, mx);
        return 7;
    }

    // record_tick_miss propagates to overrun and miss-rate ring.
    for (int i = 0; i < 5; ++i) {
        inf_esc_core_metrics_record_tick_miss();
    }
    if (inf_esc_core_metrics_test_overrun_total() != 5u) {
        std::fprintf(stderr, "[hist] overrun counter wrong\n");
        return 8;
    }
    if (inf_esc_core_metrics_miss_rate_per_1024() < 5u) {
        std::fprintf(stderr, "[hist] miss_rate_per_1024 should be >= 5\n");
        return 9;
    }

    std::fprintf(stderr,
        "[hist] OK (buckets: 60@6 / 30@9 / 10@16; P99 = %u; minmax = %u..%u)\n",
        p99, mn, mx);
    return 0;
}
