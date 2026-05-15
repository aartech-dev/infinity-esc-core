/*
 * @file metrics_minmax.cpp
 * @brief Minmax tier of the tick-phase metrics ABI (ADR 0004).
 *
 * Per ADR 0004 + metric_tier_strategy.v0.1.0.json, this tier targets
 * Remora-class + Spark boards whose RAM budget cannot host an HDR
 * histogram. State per phase: u32 min, u32 max, u64 sum, u32 hits,
 * plus a monotonic overrun counter. Total RAM footprint:
 *
 *   per-phase   = 4 + 4 + 8 + 4   = 20 bytes
 *   seven phases = 140 bytes
 *   + miss-rate ring (u8[1024])   = 1024 bytes (board may opt for a
 *                                    smaller ring at the cost of
 *                                    miss-rate granularity)
 *
 * The miss-rate ring is the only sliding-window structure; minmax
 * exposes `miss_rate_per_1024` byte across all tiers so race tuning
 * gets the same signal regardless of tier.
 *
 * read_p99 returns kReadNotSupported intentionally — fabricating a
 * percentile from min/max would lie to consumers and ADR 0004 says
 * the absent percentile must surface explicitly.
 *
 * Inner-loop priority 1 invariants: record path is lock-free, no
 * branches into cold code, no allocation, no flash, fits the
 * log:emit_wcet_* budget on Cortex-M0/M4 with margin.
 *
 * [placeholder-version: metrics_minmax.cpp v1]
 */

#include <inf_esc_core/observability/api_metrics.hpp>

#include <atomic>
#include <cstring>

namespace api = inf_esc_core::observability::metrics::api;

namespace {

using api::u8;
using api::u16;
using api::u32;
using api::i32;
using u64 = inf_esc_core::base::u64;

struct PhaseState {
    std::atomic<u32> min_cycles;
    std::atomic<u32> max_cycles;
    std::atomic<u64> sum_cycles;
    std::atomic<u32> hits;
};

constexpr u32 kMissRingBytes = 1024u; // one byte per recent tick = 1024 last ticks

PhaseState g_phase[api::kPhaseCount];
std::atomic<u32> g_overrun_total{0u};

// Ring of 0/1 markers — `1` = the corresponding tick was a miss. Used
// to compute `miss_rate_per_1024` cheaply.
std::atomic<u8>  g_miss_ring[kMissRingBytes]{};
std::atomic<u32> g_miss_ring_head{0u};

void reset_all() noexcept {
    for (u8 p = 0; p < api::kPhaseCount; ++p) {
        g_phase[p].min_cycles.store(0xFFFFFFFFu, std::memory_order_relaxed);
        g_phase[p].max_cycles.store(0u, std::memory_order_relaxed);
        g_phase[p].sum_cycles.store(0u, std::memory_order_relaxed);
        g_phase[p].hits.store(0u, std::memory_order_relaxed);
    }
    g_overrun_total.store(0u, std::memory_order_relaxed);
    for (u32 i = 0; i < kMissRingBytes; ++i) {
        g_miss_ring[i].store(0u, std::memory_order_relaxed);
    }
    g_miss_ring_head.store(0u, std::memory_order_relaxed);
}

[[gnu::always_inline]]
inline void record_miss_bit(u8 bit) noexcept {
    const u32 idx = g_miss_ring_head.fetch_add(1u, std::memory_order_relaxed)
                    % kMissRingBytes;
    g_miss_ring[idx].store(bit, std::memory_order_relaxed);
}

struct Initializer {
    Initializer() noexcept { reset_all(); }
};
Initializer g_init;

} // namespace

extern "C" {

void inf_esc_core_metrics_api_rev_1() noexcept {}

u8 inf_esc_core_metrics_active_tier() noexcept {
    return api::kTierMinmax;
}

[[gnu::hot]]
void inf_esc_core_metrics_record_tick_phase(u8 phase_id, u32 cycles) noexcept {
    if (phase_id >= api::kPhaseCount) {
        return;
    }
    PhaseState& s = g_phase[phase_id];
    u32 cur_min = s.min_cycles.load(std::memory_order_relaxed);
    while (cycles < cur_min) {
        if (s.min_cycles.compare_exchange_weak(
                cur_min, cycles, std::memory_order_relaxed)) {
            break;
        }
    }
    u32 cur_max = s.max_cycles.load(std::memory_order_relaxed);
    while (cycles > cur_max) {
        if (s.max_cycles.compare_exchange_weak(
                cur_max, cycles, std::memory_order_relaxed)) {
            break;
        }
    }
    s.sum_cycles.fetch_add(static_cast<u64>(cycles),
                           std::memory_order_relaxed);
    s.hits.fetch_add(1u, std::memory_order_relaxed);

    // Record this tick as a "successful" sample in the miss-rate ring
    // when the trace phase is recorded — by convention the last phase
    // of the inner-loop tick marks tick completion.
    if (phase_id == api::kPhaseTrace) {
        record_miss_bit(0u);
    }
}

i32 inf_esc_core_metrics_read_minmax(u8 phase_id, u32* out_min, u32* out_max) noexcept {
    if (phase_id >= api::kPhaseCount || out_min == nullptr || out_max == nullptr) {
        return api::kReadInvalid;
    }
    *out_min = g_phase[phase_id].min_cycles.load(std::memory_order_relaxed);
    *out_max = g_phase[phase_id].max_cycles.load(std::memory_order_relaxed);
    if (*out_min == 0xFFFFFFFFu) {
        // No samples yet; surface 0 / 0 instead of the sentinel min.
        *out_min = 0u;
    }
    return api::kReadOk;
}

i32 inf_esc_core_metrics_read_p99(u8 phase_id, u32* out_cycles) noexcept {
    (void)phase_id;
    (void)out_cycles;
    return api::kReadNotSupported;
}

u8 inf_esc_core_metrics_miss_rate_per_1024() noexcept {
    // Sum the bytes (each 0 or 1) in the ring.
    u32 misses = 0u;
    for (u32 i = 0; i < kMissRingBytes; ++i) {
        misses += g_miss_ring[i].load(std::memory_order_relaxed);
    }
    return static_cast<u8>(misses > 255u ? 255u : misses);
}

void inf_esc_core_metrics_reset() noexcept {
    reset_all();
}

void inf_esc_core_metrics_record_tick_miss() noexcept {
    g_overrun_total.fetch_add(1u, std::memory_order_relaxed);
    record_miss_bit(1u);
}

// Test introspection (host only).

u32 inf_esc_core_metrics_test_overrun_total() noexcept {
    return g_overrun_total.load(std::memory_order_relaxed);
}

u32 inf_esc_core_metrics_test_phase_hits(u8 phase_id) noexcept {
    if (phase_id >= api::kPhaseCount) return 0u;
    return g_phase[phase_id].hits.load(std::memory_order_relaxed);
}

u64 inf_esc_core_metrics_test_phase_sum(u8 phase_id) noexcept {
    if (phase_id >= api::kPhaseCount) return 0u;
    return g_phase[phase_id].sum_cycles.load(std::memory_order_relaxed);
}

} // extern "C"
