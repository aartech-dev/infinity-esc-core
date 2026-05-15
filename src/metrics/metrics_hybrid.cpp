/*
 * @file metrics_hybrid.cpp
 * @brief Hybrid tier of the tick-phase metrics ABI (ADR 0004).
 *
 * Per phase: 256-bucket HDR histogram (u16 each) PLUS a 256-slot
 * recent-sample ring (u16 each). The histogram side answers
 * P99 / distribution queries identically to metrics_histogram.cpp; the
 * ring side preserves the latest 256 raw samples in arrival order so
 * jitter inspection can correlate spikes to outer-loop events.
 *
 * Total RAM footprint:
 *   per-phase    = 256 * 2 + 256 * 2 = 1024 bytes
 *   seven phases = 7168 bytes (matches the policy estimate ~7 KB)
 *   + miss-rate ring (u8[1024])      = 1024 bytes
 *
 * Recent samples are u16 — cycles that exceed 65535 are clamped to
 * 0xFFFF in the ring (the histogram side still records them in the
 * highest bucket). Race-tuning tooling that wants raw cycles past the
 * clamp reads the histogram instead.
 *
 * [placeholder-version: metrics_hybrid.cpp v1]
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

constexpr u32 kBucketCount  = 256u;
constexpr u16 kBucketMaxHits = 0xFFFFu;
constexpr u32 kRecentRingLen = 256u;
constexpr u32 kMissRingBytes = 1024u;

struct PhaseStore {
    std::atomic<u16> buckets[kBucketCount];
    std::atomic<u16> recent[kRecentRingLen];
    std::atomic<u16> recent_head;
};

PhaseStore g_phase[api::kPhaseCount];
std::atomic<u32> g_overrun_total{0u};
std::atomic<u8>  g_miss_ring[kMissRingBytes]{};
std::atomic<u32> g_miss_ring_head{0u};

[[gnu::always_inline]]
inline u8 bucket_for(u32 cycles) noexcept {
    const u32 v = cycles + 1u;
    const u32 lz = __builtin_clz(v);
    const u32 idx = 31u - lz;
    return static_cast<u8>(idx > 255u ? 255u : idx);
}

void reset_all() noexcept {
    for (u8 p = 0; p < api::kPhaseCount; ++p) {
        for (u32 b = 0; b < kBucketCount; ++b) {
            g_phase[p].buckets[b].store(0u, std::memory_order_relaxed);
        }
        for (u32 r = 0; r < kRecentRingLen; ++r) {
            g_phase[p].recent[r].store(0u, std::memory_order_relaxed);
        }
        g_phase[p].recent_head.store(0u, std::memory_order_relaxed);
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
    return api::kTierHybrid;
}

[[gnu::hot]]
void inf_esc_core_metrics_record_tick_phase(u8 phase_id, u32 cycles) noexcept {
    if (phase_id >= api::kPhaseCount) {
        return;
    }
    PhaseStore& s = g_phase[phase_id];

    // Histogram side.
    const u8 b = bucket_for(cycles);
    u16 cur = s.buckets[b].load(std::memory_order_relaxed);
    while (cur < kBucketMaxHits) {
        if (s.buckets[b].compare_exchange_weak(
                cur, static_cast<u16>(cur + 1u),
                std::memory_order_relaxed)) {
            break;
        }
    }

    // Recent ring side. Clamp to u16 max if cycles overflow.
    const u16 clamped = static_cast<u16>(cycles > 0xFFFFu ? 0xFFFFu : cycles);
    const u16 head = s.recent_head.fetch_add(1u, std::memory_order_relaxed);
    s.recent[head % kRecentRingLen].store(clamped, std::memory_order_relaxed);

    if (phase_id == api::kPhaseTrace) {
        record_miss_bit(0u);
    }
}

i32 inf_esc_core_metrics_read_minmax(u8 phase_id, u32* out_min, u32* out_max) noexcept {
    if (phase_id >= api::kPhaseCount || out_min == nullptr || out_max == nullptr) {
        return api::kReadInvalid;
    }
    u32 lo_bucket = kBucketCount;
    u32 hi_bucket = 0u;
    for (u32 b = 0; b < kBucketCount; ++b) {
        if (g_phase[phase_id].buckets[b].load(std::memory_order_relaxed) > 0u) {
            if (b < lo_bucket) lo_bucket = b;
            if (b > hi_bucket) hi_bucket = b;
        }
    }
    if (lo_bucket == kBucketCount) {
        *out_min = 0u;
        *out_max = 0u;
        return api::kReadOk;
    }
    *out_min = (lo_bucket == 0u) ? 0u : (1u << lo_bucket);
    *out_max = (1u << (hi_bucket + 1u)) - 1u;
    return api::kReadOk;
}

i32 inf_esc_core_metrics_read_p99(u8 phase_id, u32* out_cycles) noexcept {
    if (phase_id >= api::kPhaseCount || out_cycles == nullptr) {
        return api::kReadInvalid;
    }
    u32 total = 0u;
    for (u32 b = 0; b < kBucketCount; ++b) {
        total += g_phase[phase_id].buckets[b].load(std::memory_order_relaxed);
    }
    if (total == 0u) {
        *out_cycles = 0u;
        return api::kReadOk;
    }
    const u32 threshold = total - (total / 100u);
    u32 cumulative = 0u;
    for (u32 b = 0; b < kBucketCount; ++b) {
        cumulative += g_phase[phase_id].buckets[b].load(std::memory_order_relaxed);
        if (cumulative >= threshold) {
            *out_cycles = (1u << (b + 1u)) - 1u;
            return api::kReadOk;
        }
    }
    *out_cycles = 0xFFFFFFFFu; // saturated
    return api::kReadOk;
}

u8 inf_esc_core_metrics_miss_rate_per_1024() noexcept {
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

// Test introspection: read the most recent N samples for a phase.

u32 inf_esc_core_metrics_test_recent_count(u8 phase_id) noexcept {
    if (phase_id >= api::kPhaseCount) return 0u;
    const u16 head = g_phase[phase_id].recent_head.load(std::memory_order_relaxed);
    return (head < kRecentRingLen) ? head : kRecentRingLen;
}

u16 inf_esc_core_metrics_test_recent_at(u8 phase_id, u32 reverse_offset) noexcept {
    if (phase_id >= api::kPhaseCount) return 0u;
    const u16 head = g_phase[phase_id].recent_head.load(std::memory_order_relaxed);
    if (head == 0u) return 0u;
    const u32 idx = (head - 1u - reverse_offset) % kRecentRingLen;
    return g_phase[phase_id].recent[idx].load(std::memory_order_relaxed);
}

u32 inf_esc_core_metrics_test_overrun_total() noexcept {
    return g_overrun_total.load(std::memory_order_relaxed);
}

} // extern "C"
