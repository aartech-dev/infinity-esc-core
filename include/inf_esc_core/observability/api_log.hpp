#pragma once
/**
 * @file api_log.hpp
 * @brief Unified observability emit ABI (LOG / EVENT / TRACE / STATE).
 *
 * Implements the contract locked in
 *   apps.schema.project/schema/modules/contract/
 *     observability_envelope.contract.v0.1.0.json
 * and ADR 0008. Every observability record across the workspace shares
 * the 16-byte envelope defined below and goes through INF_ESC_LOG.
 *
 * INNER LOOP IS PRIORITY 1. The emit path is lock-free, drop-on-overflow,
 * and WCET-bounded. It MUST NOT block, wait, allocate, retry, or take a
 * mutex. Flash persistence is an outer-loop responsibility — never
 * touched from this path.
 *
 * INF_ESC_LOG_COMPILE_CEILING is supplied by cmake from the active
 * `log:compile_*` capability atom (see cmake/observability_gate.cmake).
 * Builds without observability wired set it to 1000 so every level is
 * compiled out — including FATAL — leaving zero code in inner-loop hot
 * paths. This is acceptable on test rigs where logs are not needed.
 *
 * Source attribution: each TU defines INF_ESC_LOG_SOURCE_ID (u16) at
 * the top of its file. The CLI maps numeric ids to symbolic module
 * names via the build identity manifest.
 *
 * [placeholder-version: api_log.hpp v2]
 */

#include <inf_esc_core/base/types.hpp>

#if defined(__has_include)
#  if __has_include(<atomic>)
#    include <atomic>
#    define INF_ESC_LOG_HAVE_STD_ATOMIC 1
#  endif
#endif

#if !defined(INF_ESC_LOG_COMPILE_CEILING)
#  define INF_ESC_LOG_COMPILE_CEILING 1000u
#endif

#if !defined(INF_ESC_LOG_SOURCE_ID)
#  define INF_ESC_LOG_SOURCE_ID 0u
#endif

namespace inf_esc_core::observability::api {

using base::u8;
using base::u16;
using base::u32;

/**
 * @brief Lane identifiers carried in EnvelopeHeader::lane.
 *
 * Wire-stable. Bumping a value breaks the observability envelope
 * version and forces a rev-symbol increment.
 */
enum : u8 {
    kLaneLog   = 0u, ///< General free-form log lane.
    kLaneEvent = 1u, ///< Safety / severity-tagged events.
    kLaneTrace = 2u, ///< Inner-loop MotorTraceSample records.
    kLaneState = 3u, ///< UnifiedState snapshot records.
    kLaneCount = 4u  ///< Number of valid lanes; not a real id.
};

/**
 * @brief PSR-3 numeric level boundaries plus the Engine extension band.
 *
 * Levels 100..650 follow Monolog/PSR-3 conventions; 700..999 is the
 * Engine extension band (see api_log_engine.hpp on the Engine side).
 * Values 0..99 are reserved for test-runner sentinel marks.
 */
enum : u16 {
    kLevelDebug     = 100u, ///< Debug-only verbose messages.
    kLevelInfo      = 200u, ///< Informational notice.
    kLevelNotice    = 250u, ///< Notable but non-warning condition.
    kLevelWarning   = 300u, ///< Warning condition.
    kLevelError     = 400u, ///< Recoverable error.
    kLevelCritical  = 500u, ///< Critical condition (output may be derated).
    kLevelAlert     = 550u, ///< Action required.
    kLevelFatal     = 600u, ///< Unrecoverable; emit always survives.
    kLevelEmergency = 650u, ///< System unusable.
    kLevelPerf      = 700u, ///< Engine extension: performance/WCET signals (700..799).
    kLevelPower     = 800u, ///< Engine extension: power / thermal signals (800..899).
    kLevelRecovery  = 900u  ///< Engine extension: post-fault recovery signals (900..999).
};

/**
 * @brief EnvelopeHeader::flags bit positions.
 *
 * The flags are accumulated by the producer at emit time and read by
 * the CLI consumer at dump time. Bit positions are wire-stable.
 */
enum : u8 {
    kFlagTruncated     = (1u << 0), ///< Payload was longer than the slot capacity.
    kFlagOverflowSeen  = (1u << 1), ///< At least one earlier slot in this lane was overwritten.
    kFlagPostMortem    = (1u << 2), ///< Record was synthesised from persistent flash after reboot.
    kFlagFromInnerLoop = (1u << 3)  ///< Producer was on the inner-loop tick path.
};

/**
 * @brief 16-byte wire-stable envelope header.
 *
 * Layout is locked by static_assert. Every observability record in
 * every lane starts with this header; the per-lane payload follows.
 * CLI dump parses the header without prior knowledge of the payload
 * kind.
 */
struct EnvelopeHeader {
    u32 timestamp_us; ///< Monotonic microsecond counter; wraps at 2^32.
    u16 level;        ///< Numeric level (see kLevel*).
    u8  lane;         ///< Lane id (see kLane*).
    u8  flags;        ///< Bit field of kFlag* values.
    u32 sequence;     ///< Per-lane monotonic counter.
    u16 payload_len;  ///< Original requested payload length (not slot length).
    u16 source_id;    ///< Module identifier; atom-mapped.
};

static_assert(sizeof(EnvelopeHeader) == 16u,
              "EnvelopeHeader wire layout must be 16 bytes; bump envelope rev on intentional change.");
static_assert(alignof(EnvelopeHeader) == 4u,
              "EnvelopeHeader must be 4-byte aligned.");

/**
 * @brief Runtime filter snapshot — outer-loop publishes, inner-loop reads.
 *
 * Wire-stable 16-byte struct. The outer loop assembles a RuntimeFilter
 * (typically through Engine's profile loader) and applies it via
 * inf_esc_core_log_apply_runtime_filter. The inner loop never writes
 * this struct; it only reads the packed atomic words through
 * inf_esc_core_log_runtime_admits.
 */
struct RuntimeFilter {
    u16 lane_min_level[4];          ///< Min level per lane (>= passes).
    u16 trace_sample_period_ticks;  ///< Every N-th tick admits TRACE; 0 disables.
    u16 state_sample_period_us;     ///< Every N us admits STATE; 0 disables.
    u8  lane_mask;                  ///< Bit per lane: 0x01 LOG, 0x02 EVENT, 0x04 TRACE, 0x08 STATE.
    u8  profile_id;                 ///< Active runtime profile id (see Engine's profile loader).
    u8  _reserved[2];               ///< Padding to 16 bytes.
};

static_assert(sizeof(RuntimeFilter) == 16u,
              "RuntimeFilter must remain 16 bytes; bump rev symbol on change.");

} // namespace inf_esc_core::observability::api

// -----------------------------------------------------------------------
// C-linkage ABI at global scope. Defined here so the INF_ESC_LOG macro
// can reach the functions through their global C names without any
// using-declarations at the call site.
// -----------------------------------------------------------------------

extern "C" {

/**
 * @brief Linker-pinned revision gate.
 *
 * Tools and Engine init take the address of this symbol through a
 * volatile function pointer so a missing or mismatched observability
 * back end fails to link instead of producing UB at runtime. Bump the
 * suffix on any breaking change to the envelope or the runtime filter.
 */
void inf_esc_core_observability_api_rev_1() noexcept;

/**
 * @brief Emit one envelope into the unified observability ring.
 *
 * Lock-free, drop-on-overflow, WCET-bounded. Safe to call from the
 * inner loop. Inner-loop priority 1 invariants:
 *   - no mutex, no allocation, no flash write, no wait
 *   - cycle budget enforced by WCET CI gate (log:emit_wcet_* atom)
 *   - overflow overwrites the oldest within-lane slot and increments
 *     the per-lane overflow counter; the next surviving record carries
 *     the OVERFLOW_SEEN flag
 *
 * @param level        PSR-3 numeric level (100..600) or Engine
 *                     extension (700..999).
 * @param lane         Lane id (kLaneLog / kLaneEvent / kLaneTrace /
 *                     kLaneState). Other values are rejected.
 * @param source_id    Module identifier — atom-mapped via
 *                     observability_source_atoms.
 * @param payload      Optional payload pointer. May be null when
 *                     payload_len == 0.
 * @param payload_len  Requested payload bytes. Values larger than the
 *                     slot capacity are truncated; the record carries
 *                     the TRUNCATED flag and the original requested
 *                     length is preserved in the envelope header.
 */
void inf_esc_core_log_emit(
    inf_esc_core::base::u16 level,
    inf_esc_core::base::u8  lane,
    inf_esc_core::base::u16 source_id,
    const void* payload,
    inf_esc_core::base::u16 payload_len) noexcept;

/**
 * @brief Read the per-lane overflow counter.
 *
 * Counts the number of slots that have been overwritten on the lane
 * since the last reset. CLI dump and the mock-drift sentinel suite
 * consume this number to spot dropped intervals.
 *
 * @param lane Lane id (kLaneLog / kLaneEvent / kLaneTrace / kLaneState).
 * @return Overflow count, or 0 when the lane id is out of range.
 */
inf_esc_core::base::u32 inf_esc_core_log_overflow_total(
    inf_esc_core::base::u8 lane) noexcept;

/**
 * @brief Read the per-lane successful-emit counter.
 *
 * Successful emits include records that were later overwritten by
 * newer ones. Subtract `overflow_total` from this to get the count
 * of records still visible in the ring.
 *
 * @param lane Lane id (kLaneLog / kLaneEvent / kLaneTrace / kLaneState).
 * @return Successful emit count, or 0 when the lane id is out of range.
 */
inf_esc_core::base::u32 inf_esc_core_log_emit_total(
    inf_esc_core::base::u8 lane) noexcept;

/**
 * @brief Apply a new runtime filter.
 *
 * Outer-loop only. The inner loop reads the published atomics inline
 * via `inf_esc_core_log_runtime_admits` on the emit fast path. Null
 * pointer is a no-op.
 *
 * @param filter Caller-owned RuntimeFilter snapshot. Null is a no-op.
 */
void inf_esc_core_log_apply_runtime_filter(
    const inf_esc_core::observability::api::RuntimeFilter* filter) noexcept;

/**
 * @brief Read the active runtime filter snapshot.
 *
 * Cold path. Used by CLI dump and unit tests to confirm the current
 * lane-min levels, lane mask, sample periods, and profile id.
 *
 * @param out_filter Caller-owned RuntimeFilter buffer. Null is a no-op.
 */
void inf_esc_core_log_get_runtime_filter(
    inf_esc_core::observability::api::RuntimeFilter* out_filter) noexcept;

/**
 * @brief Drain the next un-consumed record from a lane (outer-loop only).
 *
 * The outer-loop watchdog uses this to move records from the RAM ring into
 * persistent flash. Each call advances a per-lane consumer cursor and copies
 * the next slot (16-byte envelope + payload) into `out_slot`. If the cursor
 * has fallen more than one lane's worth of slots behind the producer, the
 * intervening records were overwritten (drop-oldest); the drain skips to the
 * oldest still-present record so it never reads a stale slot.
 *
 * MUST NOT be called from the inner loop — it walks the ring at the consumer's
 * pace, which is an outer-loop responsibility.
 *
 * @param lane      Lane id (kLaneLog / kLaneEvent / kLaneTrace / kLaneState).
 * @param out_slot  Buffer receiving the raw slot bytes (header + payload).
 * @param slot_cap  Capacity of out_slot; copy is truncated to this.
 * @return 1 when a record was drained, 0 when the consumer is caught up.
 */
inf_esc_core::base::u8 inf_esc_core_log_drain_next(
    inf_esc_core::base::u8 lane, void* out_slot,
    inf_esc_core::base::u16 slot_cap) noexcept;

/**
 * @brief Number of records dropped before a lane's drain consumer could read
 * them (producer overran the consumer). Diagnostic for the flash-log backend.
 */
inf_esc_core::base::u32 inf_esc_core_log_drain_lost_total(
    inf_esc_core::base::u8 lane) noexcept;

// -----------------------------------------------------------------------
// Filter-state globals — read inline by inf_esc_core_log_runtime_admits.
// -----------------------------------------------------------------------

#if INF_ESC_LOG_HAVE_STD_ATOMIC
extern std::atomic<inf_esc_core::base::u32> inf_esc_core_log_filter_word0;
extern std::atomic<inf_esc_core::base::u32> inf_esc_core_log_filter_word1;
extern std::atomic<inf_esc_core::base::u32> inf_esc_core_log_filter_word2;
#else
extern volatile inf_esc_core::base::u32 inf_esc_core_log_filter_word0;
extern volatile inf_esc_core::base::u32 inf_esc_core_log_filter_word1;
extern volatile inf_esc_core::base::u32 inf_esc_core_log_filter_word2;
#endif

/**
 * @brief Inline runtime-admit check on the emit fast path.
 *
 * Reads the three packed filter words from atomics, checks the lane
 * mask bit, and compares against the lane's min-level threshold. Total
 * cost fits the log:emit_wcet_* budget (atomic load + bit test +
 * compare; no branches that wouldn't predict correctly).
 *
 * @param level Requested level for this emit candidate.
 * @param lane  Lane id (kLaneLog / kLaneEvent / kLaneTrace / kLaneState).
 * @return 1 when the record should be emitted, 0 to drop it.
 */
__attribute__((always_inline))
inline inf_esc_core::base::u8 inf_esc_core_log_runtime_admits(
    inf_esc_core::base::u16 level,
    inf_esc_core::base::u8 lane) noexcept {
#if INF_ESC_LOG_HAVE_STD_ATOMIC
    const inf_esc_core::base::u32 w2 =
        inf_esc_core_log_filter_word2.load(std::memory_order_relaxed);
#else
    const inf_esc_core::base::u32 w2 = inf_esc_core_log_filter_word2;
#endif
    const inf_esc_core::base::u8 mask =
        static_cast<inf_esc_core::base::u8>(w2 & 0xFFu);
    if (((mask >> (lane & 0x3u)) & 0x1u) == 0u) {
        return 0u;
    }
#if INF_ESC_LOG_HAVE_STD_ATOMIC
    const inf_esc_core::base::u32 w = (lane < 2u)
        ? inf_esc_core_log_filter_word0.load(std::memory_order_relaxed)
        : inf_esc_core_log_filter_word1.load(std::memory_order_relaxed);
#else
    const inf_esc_core::base::u32 w = (lane < 2u)
        ? inf_esc_core_log_filter_word0
        : inf_esc_core_log_filter_word1;
#endif
    const inf_esc_core::base::u16 min_level =
        static_cast<inf_esc_core::base::u16>(
            (lane & 0x1u) ? (w >> 16) : (w & 0xFFFFu));
    return (level >= min_level) ? 1u : 0u;
}

} // extern "C"

// -----------------------------------------------------------------------
// INF_ESC_LOG macro
//
// Production race builds set INF_ESC_LOG_COMPILE_CEILING = 600 (FATAL).
// Every call site with a level below 600 evaluates `if constexpr` to
// false and is eliminated by the optimiser. Zero bytes, zero cycles.
// -----------------------------------------------------------------------

/**
 * @def INF_ESC_LOG
 * @brief Two-tier observability emit macro.
 *
 * Expands to a `do { ... } while (0)` block that:
 *   1. Tests the compile-time ceiling with `if constexpr`. Levels below
 *      INF_ESC_LOG_COMPILE_CEILING are eliminated entirely.
 *   2. If admitted at compile time, checks the inline runtime filter.
 *      Denied records cost one atomic load plus a compare.
 *   3. If admitted at runtime, calls `inf_esc_core_log_emit`.
 *
 * @param level        PSR-3 numeric level or Engine extension.
 * @param lane         Lane id (kLaneLog / kLaneEvent / kLaneTrace / kLaneState).
 * @param payload_ptr  Payload pointer (may be nullptr when payload_len == 0).
 * @param payload_len  Requested payload bytes.
 */
#define INF_ESC_LOG(level, lane, payload_ptr, payload_len)                                    \
    do {                                                                                       \
        if constexpr (static_cast<unsigned>(level) >= INF_ESC_LOG_COMPILE_CEILING) {           \
            if (::inf_esc_core_log_runtime_admits(                                             \
                    static_cast<inf_esc_core::base::u16>(level),                               \
                    static_cast<inf_esc_core::base::u8>(lane))) {                              \
                ::inf_esc_core_log_emit(                                                       \
                    static_cast<inf_esc_core::base::u16>(level),                               \
                    static_cast<inf_esc_core::base::u8>(lane),                                 \
                    static_cast<inf_esc_core::base::u16>(INF_ESC_LOG_SOURCE_ID),               \
                    (payload_ptr),                                                             \
                    static_cast<inf_esc_core::base::u16>(payload_len));                        \
            }                                                                                  \
        }                                                                                      \
    } while (0)
