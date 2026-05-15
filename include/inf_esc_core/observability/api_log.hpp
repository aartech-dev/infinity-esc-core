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

/// Lane identifiers. Wire-stable; bumping values is an envelope-version
/// break.
enum : u8 {
    kLaneLog   = 0u,
    kLaneEvent = 1u,
    kLaneTrace = 2u,
    kLaneState = 3u,
    kLaneCount = 4u
};

/// PSR-3 + Engine extension level boundaries.
enum : u16 {
    kLevelDebug     = 100u,
    kLevelInfo      = 200u,
    kLevelNotice    = 250u,
    kLevelWarning   = 300u,
    kLevelError     = 400u,
    kLevelCritical  = 500u,
    kLevelAlert     = 550u,
    kLevelFatal     = 600u,
    kLevelEmergency = 650u,
    kLevelPerf      = 700u,
    kLevelPower     = 800u,
    kLevelRecovery  = 900u
};

/// Header flag bits.
enum : u8 {
    kFlagTruncated     = (1u << 0),
    kFlagOverflowSeen  = (1u << 1),
    kFlagPostMortem    = (1u << 2),
    kFlagFromInnerLoop = (1u << 3)
};

/// 16-byte wire-stable envelope header.
struct EnvelopeHeader {
    u32 timestamp_us;
    u16 level;
    u8  lane;
    u8  flags;
    u32 sequence;
    u16 payload_len;
    u16 source_id;
};

static_assert(sizeof(EnvelopeHeader) == 16u,
              "EnvelopeHeader wire layout must be 16 bytes; bump envelope rev on intentional change.");
static_assert(alignof(EnvelopeHeader) == 4u,
              "EnvelopeHeader must be 4-byte aligned.");

/// Runtime filter snapshot — outer-loop publishes, inner-loop reads.
struct RuntimeFilter {
    u16 lane_min_level[4];
    u16 trace_sample_period_ticks;
    u16 state_sample_period_us;
    u8  lane_mask;
    u8  profile_id;
    u8  _reserved[2];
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

/// Linker-pinned revision gate.
void inf_esc_core_observability_api_rev_1() noexcept;

/// Emit one envelope. Lock-free, drop-on-overflow, WCET-bounded.
void inf_esc_core_log_emit(
    inf_esc_core::base::u16 level,
    inf_esc_core::base::u8  lane,
    inf_esc_core::base::u16 source_id,
    const void* payload,
    inf_esc_core::base::u16 payload_len) noexcept;

/// Per-lane overflow counter.
inf_esc_core::base::u32 inf_esc_core_log_overflow_total(
    inf_esc_core::base::u8 lane) noexcept;

/// Per-lane emit counter (successful emits).
inf_esc_core::base::u32 inf_esc_core_log_emit_total(
    inf_esc_core::base::u8 lane) noexcept;

/// Apply a new runtime filter. Outer-loop only.
void inf_esc_core_log_apply_runtime_filter(
    const inf_esc_core::observability::api::RuntimeFilter* filter) noexcept;

/// Snapshot the active runtime filter.
void inf_esc_core_log_get_runtime_filter(
    inf_esc_core::observability::api::RuntimeFilter* out_filter) noexcept;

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

/// Inline runtime-admit. Fast path: atomic load + bit test + compare.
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
