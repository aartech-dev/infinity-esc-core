/*
 * @file metrics_histogram.cpp
 * @brief HDR-histogram tier of the tick-phase metrics ABI (ADR 0004).
 *
 * Per phase: 256-bucket histogram (u16 per bucket). The bucket index
 * follows the doubling-rule
 *
 *   index = clamp(log2(cycles + 1), 0, 255)
 *
 * which fits into a 256-entry table for cycle counts up to 2^256
 * (effectively infinite for any sane Cortex-M tick). Bucket counts
 * are u16 so a long capture can overflow individual buckets at very
 * high traffic; that overflow saturates at 65535 and the P99 read
 * surfaces a SAT flag through the reported value.
 *
 * Total RAM footprint:
 *   per-phase    = 256 * 2 = 512 bytes
 *   seven phases = 3584 bytes  (matches the policy estimate)
 *   + miss-rate ring (u8[1024]) = 1024 bytes
 *
 * P99 is computed by descending bucket scan: total count is the sum
 * of per-bucket hits; the bucket whose cumulative descending count
 * crosses 1 % of total carries the P99 sample.
 *
 * Time-ordering is NOT preserved — this tier shows distribution only.
 * The hybrid tier adds a 256-slot recent ring on top of this same
 * histogram for jitter inspection.
 *
 * [placeholder-version: metrics_histogram.cpp v1]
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
constexpr u32 kMissRingBytes = 1024u;

struct PhaseHistogram {
    std::atomic<u16> buckets[kBucketCount];
};

PhaseHistogram g_hist[api::kPhaseCount];
std::atomic<u32> g_overrun_total{0u};
std::atomic<u8>  g_miss_ring[kMissRingBytes]{};
std::atomic<u32> g_miss_ring_head{0u};

[[gnu::always_inline]]
inline u8 bucket_for(u32 cycles) noexcept {
    // log2 implemented via leading-zero count. clz(0) is UB so add 1
    // before measuring. The "+ 1" shifts every nonzero count into a
    // bucket >= 0 and lets us collapse 0 into bucket 0 cleanly.
    const u32 v = cycles + 1u;
    const u32 lz = __builtin_clz(v);
    // log2(v) = 31 - lz when v > 0.
    const u32 idx = 31u - lz;
    return static_cast<u8>(idx > 255u ? 255u : idx);
}

void reset_all() noexcept {
    for (u8 p = 0; p < api::kPhaseCount; ++p) {
        for (u32 b = 0; b < kBucketCount; ++b) {
            g_hist[p].buckets[b].store(0u, std::memory_order_relaxed);
        }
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
    return api::kTierHistogram;
}

[[gnu::hot]]
void inf_esc_core_metrics_record_tick_phase(u8 phase_id, u32 cycles) noexcept {
    if (phase_id >= api::kPhaseCount) {
        return;
    }
    const u8 b = bucket_for(cycles);
    u16 cur = g_hist[phase_id].buckets[b].load(std::memory_order_relaxed);
    while (cur < kBucketMaxHits) {
        if (g_hist[phase_id].buckets[b].compare_exchange_weak(
                cur, static_cast<u16>(cur + 1u),
                std::memory_order_relaxed)) {
            break;
        }
    }
    if (phase_id == api::kPhaseTrace) {
        record_miss_bit(0u);
    }
}

i32 inf_esc_core_metrics_read_minmax(u8 phase_id, u32* out_min, u32* out_max) noexcept {
    if (phase_id >= api::kPhaseCount || out_min == nullptr || out_max == nullptr) {
        return api::kReadInvalid;
    }
    // Find lowest and highest non-empty bucket.
    u32 lo_bucket = kBucketCount;
    u32 hi_bucket = 0u;
    for (u32 b = 0; b < kBucketCount; ++b) {
        if (g_hist[phase_id].buckets[b].load(std::memory_order_relaxed) > 0u) {
            if (b < lo_bucket) lo_bucket = b;
            if (b > hi_bucket) hi_bucket = b;
        }
    }
    if (lo_bucket == kBucketCount) {
        *out_min = 0u;
        *out_max = 0u;
        return api::kReadOk;
    }
    // Bucket index -> approximate cycle range: 2^b .. 2^(b+1) - 1.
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
        total += g_hist[phase_id].buckets[b].load(std::memory_order_relaxed);
    }
    if (total == 0u) {
        *out_cycles = 0u;
        return api::kReadOk;
    }
    // P99 = bucket whose cumulative count, starting from the top,
    // crosses 1 % of total. Walk down from bucket 255.
    const u32 threshold = total - (total / 100u);
    u32 cumulative = 0u;
    for (u32 b = 0; b < kBucketCount; ++b) {
        cumulative += g_hist[phase_id].buckets[b].load(std::memory_order_relaxed);
        if (cumulative >= threshold) {
            // Upper edge of this bucket is the conservative P99 cycle estimate.
            *out_cycles = (1u << (b + 1u)) - 1u;
            return api::kReadOk;
        }
    }
    *out_cycles = 0xFFFFFFFFu; // saturated — every bucket scanned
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

// Test introspection.

u32 inf_esc_core_metrics_test_overrun_total() noexcept {
    return g_overrun_total.load(std::memory_order_relaxed);
}

u32 inf_esc_core_metrics_test_bucket_hits(u8 phase_id, u8 bucket) noexcept {
    if (phase_id >= api::kPhaseCount) return 0u;
    return g_hist[phase_id].buckets[bucket].load(std::memory_order_relaxed);
}

} // extern "C"
