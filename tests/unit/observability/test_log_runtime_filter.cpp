/*
 * @file test_log_runtime_filter.cpp
 *
 * Verifies the runtime filter behaviour:
 *   - per-lane min-level rejects records below the configured threshold.
 *   - lane_mask zero-bit disables a lane entirely.
 *   - apply / get round-trip preserves the values.
 *   - changing filter is visible to the next emit (relaxed atomics).
 *
 * The compile ceiling is forced to DEBUG (100) so the runtime filter is
 * the active gate.
 *
 * [placeholder-version: test_log_runtime_filter.cpp v1]
 */

#define INF_ESC_LOG_COMPILE_CEILING 100u
#define INF_ESC_LOG_SOURCE_ID       0x1111u
#define INF_ESC_LOG_RAM_BYTES       2048u
#define INF_ESC_LOG_SLOT_BYTES      64u

#include "../../../src/observability/log_ring.cpp"
#include <inf_esc_core/observability/api_log.hpp>

#include <cassert>
#include <cstdio>

namespace api = inf_esc_core::observability::api;

extern "C" {
void inf_esc_core_log_test_reset() noexcept;
}

int main() {
    inf_esc_core_log_test_reset();

    // Configure: LOG admits ERROR+, EVENT admits WARNING+, others off.
    api::RuntimeFilter f{};
    f.lane_min_level[api::kLaneLog]   = api::kLevelError;
    f.lane_min_level[api::kLaneEvent] = api::kLevelWarning;
    f.lane_min_level[api::kLaneTrace] = 0xFFFFu;
    f.lane_min_level[api::kLaneState] = 0xFFFFu;
    f.lane_mask = 0x0F;
    inf_esc_core_log_apply_runtime_filter(&f);

    // Roundtrip readback.
    api::RuntimeFilter g{};
    inf_esc_core_log_get_runtime_filter(&g);
    if (g.lane_min_level[api::kLaneLog]   != api::kLevelError ||
        g.lane_min_level[api::kLaneEvent] != api::kLevelWarning ||
        g.lane_mask != 0x0F) {
        std::fprintf(stderr, "[filter] roundtrip mismatch\n");
        return 1;
    }

    // LOG below threshold — rejected.
    INF_ESC_LOG(api::kLevelInfo,    api::kLaneLog, nullptr, 0);
    INF_ESC_LOG(api::kLevelWarning, api::kLaneLog, nullptr, 0);
    if (inf_esc_core_log_emit_total(api::kLaneLog) != 0u) {
        std::fprintf(stderr, "[filter] LOG below ERROR was admitted\n");
        return 2;
    }

    // LOG at and above threshold — admitted.
    INF_ESC_LOG(api::kLevelError,   api::kLaneLog, nullptr, 0);
    INF_ESC_LOG(api::kLevelFatal,   api::kLaneLog, nullptr, 0);
    if (inf_esc_core_log_emit_total(api::kLaneLog) != 2u) {
        std::fprintf(stderr, "[filter] LOG ERROR+ not admitted (got %u)\n",
                     inf_esc_core_log_emit_total(api::kLaneLog));
        return 3;
    }

    // EVENT — different threshold.
    INF_ESC_LOG(api::kLevelInfo,     api::kLaneEvent, nullptr, 0);
    INF_ESC_LOG(api::kLevelWarning,  api::kLaneEvent, nullptr, 0);
    INF_ESC_LOG(api::kLevelCritical, api::kLaneEvent, nullptr, 0);
    if (inf_esc_core_log_emit_total(api::kLaneEvent) != 2u) {
        std::fprintf(stderr, "[filter] EVENT WARNING+ count wrong (got %u)\n",
                     inf_esc_core_log_emit_total(api::kLaneEvent));
        return 4;
    }

    // TRACE / STATE — off entirely.
    INF_ESC_LOG(api::kLevelDebug, api::kLaneTrace, nullptr, 0);
    INF_ESC_LOG(api::kLevelInfo,  api::kLaneState, nullptr, 0);
    if (inf_esc_core_log_emit_total(api::kLaneTrace) != 0u ||
        inf_esc_core_log_emit_total(api::kLaneState) != 0u) {
        std::fprintf(stderr, "[filter] TRACE/STATE admitted despite OFF threshold\n");
        return 5;
    }

    // Mask off LOG entirely — even FATAL gets denied.
    f.lane_mask = 0x02;  // EVENT only
    inf_esc_core_log_apply_runtime_filter(&f);
    INF_ESC_LOG(api::kLevelFatal, api::kLaneLog, nullptr, 0);
    if (inf_esc_core_log_emit_total(api::kLaneLog) != 2u) {
        std::fprintf(stderr, "[filter] LOG FATAL passed despite lane_mask=0x02\n");
        return 6;
    }

    std::fprintf(stderr, "[filter] OK (level threshold + mask + roundtrip)\n");
    return 0;
}
