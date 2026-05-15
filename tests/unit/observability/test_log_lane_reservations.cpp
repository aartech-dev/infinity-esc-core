/*
 * @file test_log_lane_reservations.cpp
 *
 * Verifies that the four lanes have separate, non-overlapping slot
 * regions and that filling one lane does not affect the others. This
 * is the safety property that prevents high-rate TRACE noise from
 * displacing a critical SafetyEvent slot.
 *
 * [placeholder-version: test_log_lane_reservations.cpp v1]
 */

#define INF_ESC_LOG_COMPILE_CEILING 100u
#define INF_ESC_LOG_SOURCE_ID       0x3333u
#define INF_ESC_LOG_RAM_BYTES       2048u
#define INF_ESC_LOG_SLOT_BYTES      64u

#include "../../../src/observability/log_ring.cpp"
#include <inf_esc_core/observability/api_log.hpp>

#include <cstdio>

namespace api = inf_esc_core::observability::api;

extern "C" {
void inf_esc_core_log_test_reset() noexcept;
api::u32 inf_esc_core_log_test_lane_slot_count(api::u8) noexcept;
api::u32 inf_esc_core_log_test_lane_offset(api::u8) noexcept;
api::u32 inf_esc_core_log_test_total_slots() noexcept;
}

int main() {
    inf_esc_core_log_test_reset();

    // Inspect partition layout.
    const auto total      = inf_esc_core_log_test_total_slots();
    const auto log_slots  = inf_esc_core_log_test_lane_slot_count(api::kLaneLog);
    const auto event_slots = inf_esc_core_log_test_lane_slot_count(api::kLaneEvent);
    const auto trace_slots = inf_esc_core_log_test_lane_slot_count(api::kLaneTrace);
    const auto state_slots = inf_esc_core_log_test_lane_slot_count(api::kLaneState);

    const auto log_off   = inf_esc_core_log_test_lane_offset(api::kLaneLog);
    const auto event_off = inf_esc_core_log_test_lane_offset(api::kLaneEvent);
    const auto trace_off = inf_esc_core_log_test_lane_offset(api::kLaneTrace);
    const auto state_off = inf_esc_core_log_test_lane_offset(api::kLaneState);

    // Non-zero counts on every lane.
    if (log_slots == 0u || event_slots == 0u ||
        trace_slots == 0u || state_slots == 0u) {
        std::fprintf(stderr, "[lanes] one or more lanes empty: log=%u event=%u trace=%u state=%u\n",
                     log_slots, event_slots, trace_slots, state_slots);
        return 1;
    }

    // Non-overlapping ranges, ordered LOG < EVENT < TRACE < STATE.
    if (!(log_off == 0u &&
          event_off == log_off + log_slots &&
          trace_off == event_off + event_slots &&
          state_off == trace_off + trace_slots)) {
        std::fprintf(stderr,
            "[lanes] regions overlap or out of order: "
            "LOG=[%u..%u) EVENT=[%u..%u) TRACE=[%u..%u) STATE=[%u..%u)\n",
            log_off, log_off+log_slots,
            event_off, event_off+event_slots,
            trace_off, trace_off+trace_slots,
            state_off, state_off+state_slots);
        return 2;
    }
    if (state_off + state_slots > total) {
        std::fprintf(stderr, "[lanes] partitions exceed total slot count\n");
        return 3;
    }

    // Open every lane wide on the runtime filter so admit is not the gate.
    api::RuntimeFilter f{};
    for (auto& l : f.lane_min_level) l = 100u;
    f.lane_mask = 0x0F;
    inf_esc_core_log_apply_runtime_filter(&f);

    // Saturate TRACE by 10x. EVENT must still be empty / pristine.
    for (api::u32 i = 0; i < trace_slots * 10u; ++i) {
        api::u32 p = i;
        INF_ESC_LOG(api::kLevelDebug, api::kLaneTrace, &p, sizeof(p));
    }
    if (inf_esc_core_log_emit_total(api::kLaneEvent) != 0u) {
        std::fprintf(stderr, "[lanes] EVENT counter changed during TRACE flood\n");
        return 4;
    }
    if (inf_esc_core_log_overflow_total(api::kLaneEvent) != 0u) {
        std::fprintf(stderr, "[lanes] EVENT overflow non-zero after TRACE flood\n");
        return 5;
    }

    // Now emit one EVENT — must succeed even with TRACE saturated.
    api::u32 ev_payload = 0xEEEEu;
    INF_ESC_LOG(api::kLevelCritical, api::kLaneEvent, &ev_payload, sizeof(ev_payload));
    if (inf_esc_core_log_emit_total(api::kLaneEvent) != 1u) {
        std::fprintf(stderr, "[lanes] EVENT did not emit after TRACE saturation\n");
        return 6;
    }
    if (inf_esc_core_log_overflow_total(api::kLaneEvent) != 0u) {
        std::fprintf(stderr, "[lanes] EVENT overflow rose despite within capacity\n");
        return 7;
    }

    std::fprintf(stderr,
        "[lanes] OK (LOG=%u EVENT=%u TRACE=%u STATE=%u; sum=%u total=%u; "
        "TRACE saturation did not bleed into EVENT)\n",
        log_slots, event_slots, trace_slots, state_slots,
        log_slots+event_slots+trace_slots+state_slots, total);
    return 0;
}
