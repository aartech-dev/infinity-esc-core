/*
 * @file log_ring.cpp
 * @brief Lock-free unified observability ring (LOG / EVENT / TRACE / STATE).
 *
 * Implements the contract locked in
 *   apps.schema.project/schema/modules/contract/
 *     observability_envelope.contract.v0.1.0.json
 * Per ADR 0008 the four observability lanes share one physical buffer
 * partitioned into per-lane reservations. Each lane has its own claim
 * index + overflow counter; lane writers never evict slots from another
 * lane's reserved region.
 *
 * INNER LOOP IS PRIORITY 1. The emit path performs at most:
 *   - one atomic load of the runtime filter (inlined into the caller)
 *   - one atomic fetch_add on the lane's claim index
 *   - memcpy(header, payload)
 *   - one release-fence
 *   - one atomic increment on the lane's emit counter
 * No mutex, no allocation, no flash, no wait. Drop-on-overflow only.
 *
 * Ring sizing is static. The cmake bridge supplies:
 *   - INF_ESC_LOG_RAM_BYTES (total ring storage)
 *   - INF_ESC_LOG_SLOT_BYTES (per-slot size, 32 / 64 / 128)
 * and reserved-slot percentages are spec defaults (EVENT 25 %, LOG 15 %
 * + drift, TRACE 40 %, STATE 20 %).
 *
 * [placeholder-version: log_ring.cpp v2]
 */

#include <inf_esc_core/observability/api_log.hpp>

#include <atomic>
#include <cstring>

namespace api = inf_esc_core::observability::api;

namespace {

using api::u8;
using api::u16;
using api::u32;
using api::EnvelopeHeader;
using api::RuntimeFilter;

// ---------------------------------------------------------------------
// Static ring sizing
// ---------------------------------------------------------------------

#ifndef INF_ESC_LOG_RAM_BYTES
#  define INF_ESC_LOG_RAM_BYTES 2048u
#endif

#ifndef INF_ESC_LOG_SLOT_BYTES
#  define INF_ESC_LOG_SLOT_BYTES 64u
#endif

constexpr u32 kTotalBytes = INF_ESC_LOG_RAM_BYTES;
constexpr u16 kSlotBytes  = INF_ESC_LOG_SLOT_BYTES;

static_assert(kSlotBytes == 32u || kSlotBytes == 64u || kSlotBytes == 128u,
              "INF_ESC_LOG_SLOT_BYTES must be 32 / 64 / 128 (atom-mapped).");
static_assert(kTotalBytes % kSlotBytes == 0u,
              "RAM budget must be a whole number of slots.");

constexpr u32 kTotalSlots = kTotalBytes / kSlotBytes;
static_assert(kTotalSlots >= 16u,
              "Need at least 16 slots so per-lane reservations are meaningful.");

constexpr u32 kSlotsEvent = (kTotalSlots * 25u) / 100u;
constexpr u32 kSlotsState = (kTotalSlots * 20u) / 100u;
constexpr u32 kSlotsTrace = (kTotalSlots * 40u) / 100u;
constexpr u32 kSlotsLog   = kTotalSlots - kSlotsEvent - kSlotsState - kSlotsTrace;

static_assert(kSlotsLog >= 2u && kSlotsEvent >= 2u
              && kSlotsTrace >= 2u && kSlotsState >= 2u,
              "Every lane needs at least two slots so a single drop does "
              "not freeze its sequence counter.");

constexpr u32 floor_pow2(u32 v) noexcept {
    u32 r = 1u;
    while ((r << 1) <= v) {
        r <<= 1;
    }
    return r;
}

constexpr u32 kSlotsLogPow2   = floor_pow2(kSlotsLog);
constexpr u32 kSlotsEventPow2 = floor_pow2(kSlotsEvent);
constexpr u32 kSlotsTracePow2 = floor_pow2(kSlotsTrace);
constexpr u32 kSlotsStatePow2 = floor_pow2(kSlotsState);

constexpr u32 kMaskLog   = kSlotsLogPow2   - 1u;
constexpr u32 kMaskEvent = kSlotsEventPow2 - 1u;
constexpr u32 kMaskTrace = kSlotsTracePow2 - 1u;
constexpr u32 kMaskState = kSlotsStatePow2 - 1u;

constexpr u32 kOffsetLog   = 0u;
constexpr u32 kOffsetEvent = kSlotsLogPow2;
constexpr u32 kOffsetTrace = kOffsetEvent + kSlotsEventPow2;
constexpr u32 kOffsetState = kOffsetTrace + kSlotsTracePow2;

static_assert(kOffsetState + kSlotsStatePow2 <= kTotalSlots,
              "Lane partitioning exceeds total buffer.");

// ---------------------------------------------------------------------
// Storage
// ---------------------------------------------------------------------

alignas(8) u8 g_ring_storage[kTotalBytes] = {};

struct LaneState {
    std::atomic<u32> claim_idx{0u};
    std::atomic<u32> overflow_total{0u};
    std::atomic<u32> emit_total{0u};
    std::atomic<u32> sequence_counter{0u};
    u32 drain_cursor{0u};   ///< outer-loop consumer position (single reader)
    u32 drain_lost{0u};     ///< records overwritten before the drain read them
};

LaneState g_lanes[4];

[[gnu::always_inline]]
inline u32 timestamp_us_now() noexcept {
    // Host-portable monotonic source for stage B. Target builds at
    // stage E swap this for the board bench API DWT->CYCCNT reader.
    static std::atomic<u32> g_host_tick{0u};
    return g_host_tick.fetch_add(1u, std::memory_order_relaxed);
}

[[gnu::always_inline]]
inline u32 lane_mask_for(u8 lane) noexcept {
    switch (lane) {
        case api::kLaneLog:   return kMaskLog;
        case api::kLaneEvent: return kMaskEvent;
        case api::kLaneTrace: return kMaskTrace;
        case api::kLaneState: return kMaskState;
        default:              return 0u;
    }
}

[[gnu::always_inline]]
inline u32 lane_offset_for(u8 lane) noexcept {
    switch (lane) {
        case api::kLaneLog:   return kOffsetLog;
        case api::kLaneEvent: return kOffsetEvent;
        case api::kLaneTrace: return kOffsetTrace;
        case api::kLaneState: return kOffsetState;
        default:              return 0u;
    }
}

[[gnu::always_inline]]
inline u32 lane_size_for(u8 lane) noexcept {
    switch (lane) {
        case api::kLaneLog:   return kSlotsLogPow2;
        case api::kLaneEvent: return kSlotsEventPow2;
        case api::kLaneTrace: return kSlotsTracePow2;
        case api::kLaneState: return kSlotsStatePow2;
        default:              return 0u;
    }
}

} // namespace

// ---------------------------------------------------------------------
// Filter-state globals at global scope (must match the header decl).
// ---------------------------------------------------------------------

std::atomic<u32> inf_esc_core_log_filter_word0{
    (static_cast<u32>(api::kLevelFatal)   <<  0) |
    (static_cast<u32>(api::kLevelWarning) << 16)
};
std::atomic<u32> inf_esc_core_log_filter_word1{
    (static_cast<u32>(0xFFFFu) <<  0) |
    (static_cast<u32>(0xFFFFu) << 16)
};
std::atomic<u32> inf_esc_core_log_filter_word2{
    0x03u
};

// ---------------------------------------------------------------------
// Public C-linkage ABI
// ---------------------------------------------------------------------

extern "C" {

void inf_esc_core_observability_api_rev_1() noexcept {}

[[gnu::hot]]
void inf_esc_core_log_emit(u16 level, u8 lane, u16 source_id,
                           const void* payload, u16 payload_len) noexcept {
    if (lane >= api::kLaneCount) {
        return;
    }
    LaneState& s = g_lanes[lane];

    const u32 claim = s.claim_idx.fetch_add(1u, std::memory_order_relaxed);
    const u32 mask  = lane_mask_for(lane);
    const u32 base  = lane_offset_for(lane);
    const u32 slot  = base + (claim & mask);
    const u32 lane_size = lane_size_for(lane);

    if (claim >= lane_size) {
        s.overflow_total.fetch_add(1u, std::memory_order_relaxed);
    }

    const u16 max_payload = static_cast<u16>(kSlotBytes - sizeof(EnvelopeHeader));
    const bool truncated = (payload_len > max_payload);
    const bool overflow_seen = (claim >= lane_size);
    u8 flags = 0u;
    if (truncated)     flags = static_cast<u8>(flags | api::kFlagTruncated);
    if (overflow_seen) flags = static_cast<u8>(flags | api::kFlagOverflowSeen);
    const u16 written_len = truncated ? max_payload : payload_len;
    const u32 seq = s.sequence_counter.fetch_add(1u, std::memory_order_relaxed);

    EnvelopeHeader hdr{};
    hdr.timestamp_us = timestamp_us_now();
    hdr.level        = level;
    hdr.lane         = lane;
    hdr.flags        = flags;
    hdr.sequence     = seq;
    hdr.payload_len  = payload_len;
    hdr.source_id    = source_id;

    u8* dst = &g_ring_storage[slot * kSlotBytes];
    std::memcpy(dst, &hdr, sizeof(hdr));
    if (payload != nullptr && written_len > 0u) {
        std::memcpy(dst + sizeof(hdr), payload, written_len);
    }

    std::atomic_thread_fence(std::memory_order_release);
    s.emit_total.fetch_add(1u, std::memory_order_relaxed);
}

u32 inf_esc_core_log_overflow_total(u8 lane) noexcept {
    if (lane >= api::kLaneCount) return 0u;
    return g_lanes[lane].overflow_total.load(std::memory_order_relaxed);
}

u32 inf_esc_core_log_emit_total(u8 lane) noexcept {
    if (lane >= api::kLaneCount) return 0u;
    return g_lanes[lane].emit_total.load(std::memory_order_relaxed);
}

void inf_esc_core_log_apply_runtime_filter(const RuntimeFilter* filter) noexcept {
    if (filter == nullptr) return;
    const u32 w0 = (static_cast<u32>(filter->lane_min_level[0]) <<  0) |
                   (static_cast<u32>(filter->lane_min_level[1]) << 16);
    const u32 w1 = (static_cast<u32>(filter->lane_min_level[2]) <<  0) |
                   (static_cast<u32>(filter->lane_min_level[3]) << 16);
    const u32 w2 = (static_cast<u32>(filter->lane_mask)                 <<  0) |
                   (static_cast<u32>(filter->profile_id)                <<  8) |
                   (static_cast<u32>(filter->trace_sample_period_ticks) << 16);
    inf_esc_core_log_filter_word0.store(w0, std::memory_order_relaxed);
    inf_esc_core_log_filter_word1.store(w1, std::memory_order_relaxed);
    inf_esc_core_log_filter_word2.store(w2, std::memory_order_relaxed);
}

void inf_esc_core_log_get_runtime_filter(RuntimeFilter* out_filter) noexcept {
    if (out_filter == nullptr) return;
    const u32 w0 = inf_esc_core_log_filter_word0.load(std::memory_order_relaxed);
    const u32 w1 = inf_esc_core_log_filter_word1.load(std::memory_order_relaxed);
    const u32 w2 = inf_esc_core_log_filter_word2.load(std::memory_order_relaxed);
    out_filter->lane_min_level[0] = static_cast<u16>(w0 & 0xFFFFu);
    out_filter->lane_min_level[1] = static_cast<u16>(w0 >> 16);
    out_filter->lane_min_level[2] = static_cast<u16>(w1 & 0xFFFFu);
    out_filter->lane_min_level[3] = static_cast<u16>(w1 >> 16);
    out_filter->lane_mask                 = static_cast<u8> (w2 & 0xFFu);
    out_filter->profile_id                = static_cast<u8> ((w2 >> 8) & 0xFFu);
    out_filter->trace_sample_period_ticks = static_cast<u16>(w2 >> 16);
    out_filter->state_sample_period_us    = 0u;
    out_filter->_reserved[0] = 0u;
    out_filter->_reserved[1] = 0u;
}

u8 inf_esc_core_log_drain_next(u8 lane, void* out_slot, u16 slot_cap) noexcept {
    if (lane >= api::kLaneCount || out_slot == nullptr) {
        return 0u;
    }
    LaneState& s = g_lanes[lane];
    const u32 emitted = s.emit_total.load(std::memory_order_acquire);
    if (s.drain_cursor >= emitted) {
        return 0u; // caught up
    }
    const u32 lane_sz = lane_size_for(lane);
    // If the producer overran the consumer, the oldest still-present record is
    // emitted - lane_sz; skip the lost ones and count them.
    if (lane_sz != 0u && (emitted - s.drain_cursor) > lane_sz) {
        s.drain_lost += (emitted - s.drain_cursor) - lane_sz;
        s.drain_cursor = emitted - lane_sz;
    }
    const u32 mask = lane_mask_for(lane);
    const u32 base = lane_offset_for(lane);
    const u32 slot = base + (s.drain_cursor & mask);
    const u16 n = (slot_cap < kSlotBytes) ? slot_cap : static_cast<u16>(kSlotBytes);
    std::memcpy(out_slot, &g_ring_storage[slot * kSlotBytes], n);
    s.drain_cursor += 1u;
    return 1u;
}

u32 inf_esc_core_log_drain_lost_total(u8 lane) noexcept {
    if (lane >= api::kLaneCount) return 0u;
    return g_lanes[lane].drain_lost;
}

// Test introspection — host only.

u32 inf_esc_core_log_test_lane_slot_count(u8 lane) noexcept {
    return lane_size_for(lane);
}

u32 inf_esc_core_log_test_lane_offset(u8 lane) noexcept {
    return lane_offset_for(lane);
}

u32 inf_esc_core_log_test_total_slots() noexcept {
    return kTotalSlots;
}

u32 inf_esc_core_log_test_slot_bytes() noexcept {
    return kSlotBytes;
}

const u8* inf_esc_core_log_test_storage_ptr() noexcept {
    return g_ring_storage;
}

void inf_esc_core_log_test_reset() noexcept {
    for (u8 i = 0; i < api::kLaneCount; ++i) {
        g_lanes[i].claim_idx.store(0u, std::memory_order_relaxed);
        g_lanes[i].overflow_total.store(0u, std::memory_order_relaxed);
        g_lanes[i].emit_total.store(0u, std::memory_order_relaxed);
        g_lanes[i].sequence_counter.store(0u, std::memory_order_relaxed);
        g_lanes[i].drain_cursor = 0u;
        g_lanes[i].drain_lost = 0u;
    }
    std::memset(g_ring_storage, 0, sizeof(g_ring_storage));
}

} // extern "C"
