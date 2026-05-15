/*
 * @file test_metrics_hybrid.cpp
 *
 * Per-tier unit test for the hybrid metrics back end.
 * Adds two assertions on top of the histogram-tier behaviour:
 *   - active_tier returns kTierHybrid.
 *   - the 256-slot recent ring preserves the last samples in arrival
 *     order so jitter inspection works (recent_at(0) is the latest).
 *
 * [placeholder-version: test_metrics_hybrid.cpp v1]
 */

#include "../../../src/metrics/metrics_hybrid.cpp"
#include <inf_esc_core/observability/api_metrics.hpp>

#include <cstdio>

namespace api = inf_esc_core::observability::metrics::api;

extern "C" {
inf_esc_core::base::u32 inf_esc_core_metrics_test_overrun_total() noexcept;
inf_esc_core::base::u32 inf_esc_core_metrics_test_recent_count(
    inf_esc_core::base::u8) noexcept;
inf_esc_core::base::u16 inf_esc_core_metrics_test_recent_at(
    inf_esc_core::base::u8, inf_esc_core::base::u32) noexcept;
}

int main() {
    if (inf_esc_core_metrics_active_tier() != api::kTierHybrid) {
        std::fprintf(stderr, "[hybrid] wrong active tier\n");
        return 1;
    }

    inf_esc_core_metrics_reset();

    // Push three known samples on kPhaseModulation.
    inf_esc_core_metrics_record_tick_phase(api::kPhaseModulation, 100u);
    inf_esc_core_metrics_record_tick_phase(api::kPhaseModulation, 200u);
    inf_esc_core_metrics_record_tick_phase(api::kPhaseModulation, 300u);

    if (inf_esc_core_metrics_test_recent_count(api::kPhaseModulation) != 3u) {
        std::fprintf(stderr, "[hybrid] recent_count wrong\n");
        return 2;
    }
    // Latest first (reverse_offset = 0).
    if (inf_esc_core_metrics_test_recent_at(api::kPhaseModulation, 0u) != 300u) {
        std::fprintf(stderr, "[hybrid] recent[0] != 300\n");
        return 3;
    }
    if (inf_esc_core_metrics_test_recent_at(api::kPhaseModulation, 1u) != 200u) {
        std::fprintf(stderr, "[hybrid] recent[1] != 200\n");
        return 4;
    }
    if (inf_esc_core_metrics_test_recent_at(api::kPhaseModulation, 2u) != 100u) {
        std::fprintf(stderr, "[hybrid] recent[2] != 100\n");
        return 5;
    }

    // P99 path also works (shared histogram side).
    for (int i = 0; i < 100; ++i) {
        inf_esc_core_metrics_record_tick_phase(api::kPhaseInput, 50u);
    }
    inf_esc_core::base::u32 p99 = 0u;
    if (inf_esc_core_metrics_read_p99(api::kPhaseInput, &p99) != api::kReadOk) {
        std::fprintf(stderr, "[hybrid] read_p99 failed\n");
        return 6;
    }
    if (p99 == 0u) {
        std::fprintf(stderr, "[hybrid] P99 == 0 for non-empty histogram\n");
        return 7;
    }

    // Clamp test: cycles past u16 max should clamp in the recent ring
    // but still be recorded in the histogram.
    inf_esc_core_metrics_reset();
    inf_esc_core_metrics_record_tick_phase(api::kPhaseSafety, 200000u);
    if (inf_esc_core_metrics_test_recent_at(api::kPhaseSafety, 0u) != 0xFFFFu) {
        std::fprintf(stderr, "[hybrid] overflow clamp in recent ring failed\n");
        return 8;
    }

    std::fprintf(stderr,
        "[hybrid] OK (active tier %u, recent ring preserves arrival order, "
        "P99 = %u, overflow clamp at u16 max)\n",
        inf_esc_core_metrics_active_tier(), p99);
    return 0;
}
