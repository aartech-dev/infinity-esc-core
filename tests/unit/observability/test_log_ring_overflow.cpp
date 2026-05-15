/*
 * @file test_log_ring_overflow.cpp
 *
 * Verifies drop-on-overflow behaviour:
 *   - The lane's claim index wraps after lane_slot_count emits.
 *   - overflow_total counter increments on every overwrite.
 *   - records carry the OVERFLOW_SEEN flag once the lane has wrapped.
 *   - the ring NEVER blocks; emit returns inside the WCET budget even
 *     when the lane is saturated (host-side timing check is loose
 *     because OS noise; the assertion is "no deadlock / no allocation").
 *
 * [placeholder-version: test_log_ring_overflow.cpp v1]
 */

#define INF_ESC_LOG_COMPILE_CEILING 100u
#define INF_ESC_LOG_SOURCE_ID       0x2222u
#define INF_ESC_LOG_RAM_BYTES       2048u
#define INF_ESC_LOG_SLOT_BYTES      64u

#include "../../../src/observability/log_ring.cpp"
#include <inf_esc_core/observability/api_log.hpp>

#include <cassert>
#include <chrono>
#include <cstdio>

namespace api = inf_esc_core::observability::api;

extern "C" {
void inf_esc_core_log_test_reset() noexcept;
inf_esc_core::observability::api::u32 inf_esc_core_log_test_lane_slot_count(
    inf_esc_core::observability::api::u8) noexcept;
inf_esc_core::observability::api::u32 inf_esc_core_log_test_lane_offset(
    inf_esc_core::observability::api::u8) noexcept;
inf_esc_core::observability::api::u32 inf_esc_core_log_test_slot_bytes() noexcept;
const inf_esc_core::observability::api::u8* inf_esc_core_log_test_storage_ptr() noexcept;
}

int main() {
    inf_esc_core_log_test_reset();

    // Open every lane wide.
    api::RuntimeFilter f{};
    for (auto& l : f.lane_min_level) l = 100u;
    f.lane_mask = 0x0F;
    inf_esc_core_log_apply_runtime_filter(&f);

    const auto trace_slots = inf_esc_core_log_test_lane_slot_count(api::kLaneTrace);
    if (trace_slots < 4u) {
        std::fprintf(stderr, "[overflow] trace lane has only %u slots; need 4+\n",
                     static_cast<unsigned>(trace_slots));
        return 1;
    }

    // Fill TRACE exactly to capacity. No overflow yet.
    for (api::u32 i = 0; i < trace_slots; ++i) {
        const api::u32 payload = i;
        INF_ESC_LOG(api::kLevelDebug, api::kLaneTrace, &payload, sizeof(payload));
    }
    if (inf_esc_core_log_overflow_total(api::kLaneTrace) != 0u) {
        std::fprintf(stderr, "[overflow] overflow seen before wrap (got %u)\n",
                     inf_esc_core_log_overflow_total(api::kLaneTrace));
        return 2;
    }
    if (inf_esc_core_log_emit_total(api::kLaneTrace) != trace_slots) {
        std::fprintf(stderr, "[overflow] emit_total != trace_slots (%u vs %u)\n",
                     inf_esc_core_log_emit_total(api::kLaneTrace),
                     static_cast<unsigned>(trace_slots));
        return 3;
    }

    // Push 3*trace_slots more — every one is an overwrite.
    const auto start = std::chrono::steady_clock::now();
    for (api::u32 i = 0; i < 3u * trace_slots; ++i) {
        const api::u32 payload = 0xCAFE0000u | i;
        INF_ESC_LOG(api::kLevelDebug, api::kLaneTrace, &payload, sizeof(payload));
    }
    const auto elapsed = std::chrono::steady_clock::now() - start;
    const auto elapsed_us = std::chrono::duration_cast<std::chrono::microseconds>(elapsed).count();

    if (inf_esc_core_log_overflow_total(api::kLaneTrace) != 3u * trace_slots) {
        std::fprintf(stderr, "[overflow] overflow_total mismatch (got %u expected %u)\n",
                     inf_esc_core_log_overflow_total(api::kLaneTrace),
                     static_cast<unsigned>(3u * trace_slots));
        return 4;
    }
    if (inf_esc_core_log_emit_total(api::kLaneTrace) != 4u * trace_slots) {
        std::fprintf(stderr, "[overflow] emit_total after overwrite wrong\n");
        return 5;
    }

    // Loose timing sanity: 3*trace_slots emits should not take seconds.
    // Even a host-side debug build should finish in well under 100 ms.
    if (elapsed_us > 100000) {
        std::fprintf(stderr, "[overflow] %lld us for %u emits — too slow, suspect deadlock\n",
                     static_cast<long long>(elapsed_us),
                     static_cast<unsigned>(3u * trace_slots));
        return 6;
    }

    // Inspect the latest record to verify OVERFLOW_SEEN flag is set.
    const auto* storage = inf_esc_core_log_test_storage_ptr();
    const auto slot_bytes = inf_esc_core_log_test_slot_bytes();
    const auto trace_offset = inf_esc_core_log_test_lane_offset(api::kLaneTrace);
    const api::EnvelopeHeader* last_hdr = reinterpret_cast<const api::EnvelopeHeader*>(
        storage + (trace_offset + ((4u * trace_slots - 1u) & (trace_slots - 1u))) * slot_bytes);
    if ((last_hdr->flags & api::kFlagOverflowSeen) == 0u) {
        std::fprintf(stderr, "[overflow] last record missing OVERFLOW_SEEN flag (flags=0x%02x)\n",
                     last_hdr->flags);
        return 7;
    }

    std::fprintf(stderr, "[overflow] OK (lane=%u, %u emits in %lld us, overflow=%u)\n",
                 api::kLaneTrace, static_cast<unsigned>(4u * trace_slots),
                 static_cast<long long>(elapsed_us),
                 inf_esc_core_log_overflow_total(api::kLaneTrace));
    return 0;
}
