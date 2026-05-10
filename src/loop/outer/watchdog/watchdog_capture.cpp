/**
 * @file watchdog_capture.cpp
 * @brief Core UnifiedState capture ring buffer (outer-loop scope).
 *
 * Non-blocking ring buffer fed by the `capture` watchdog sink. Used by
 * validation / debug consumers to read back the most recent records.
 *
 * Implementation:
 *  - Fixed-size static storage (compile-time capacity).
 *  - Single writer (the capture sink).
 *  - Overwrite-oldest policy on overflow; drop_count tracks the number
 *    of overwritten entries since the last reset.
 *
 * Concurrency: single writer / single reader. The reader walks via
 * read(index) and may run concurrently with the writer; readers may see
 * a partially-overwritten frame near the head if they iterate while the
 * sink is mid-store, which is acceptable for diagnostic use.
 *
 * [placeholder-version: watchdog_capture.cpp v2]
 */

#include <inf_esc_core/loop/outer/watchdog/api_capture.hpp>
#include <inf_esc_core/loop/outer/watchdog/detail/watchdog_capture_internal.hpp>

#ifndef INF_ESC_CORE_WATCHDOG_CAPTURE_CAPACITY
#define INF_ESC_CORE_WATCHDOG_CAPTURE_CAPACITY 64
#endif

static_assert(INF_ESC_CORE_WATCHDOG_CAPTURE_CAPACITY > 0,
              "INF_ESC_CORE_WATCHDOG_CAPTURE_CAPACITY must be positive.");

namespace capture_api = inf_esc_core::loop::outer::watchdog::capture::api;
namespace unified_state_api = inf_esc_core::loop::outer::watchdog::unified_state::api;
namespace capture_detail = inf_esc_core::loop::outer::watchdog::capture::detail;

namespace {

static constexpr capture_api::u32 kCaptureCapacity =
    static_cast<capture_api::u32>(INF_ESC_CORE_WATCHDOG_CAPTURE_CAPACITY);

static unified_state_api::UnifiedStateRecord g_capture_records[kCaptureCapacity]{};
static capture_api::CaptureStats g_capture_stats{
    kCaptureCapacity,
    0u,
    0u,
    0u,
    0u};
static capture_api::u32 g_capture_write_index = 0u;

inline capture_api::u32 oldest_slot_index() noexcept {
    if (g_capture_stats.count >= kCaptureCapacity) {
        return g_capture_write_index;
    }
    return 0u;
}

} // namespace

namespace inf_esc_core::loop::outer::watchdog::capture::detail {

void clear_capture() noexcept {
    g_capture_stats.capacity = kCaptureCapacity;
    g_capture_stats.count = 0u;
    g_capture_stats.drop_count = 0u;
    g_capture_stats.total_written = 0u;
    g_capture_stats.latest_sequence = 0u;
    g_capture_write_index = 0u;
}

void store_record(const unified_state_api::UnifiedStateRecord& record) noexcept {
    g_capture_records[g_capture_write_index] = record;
    g_capture_write_index = (g_capture_write_index + 1u) % kCaptureCapacity;

    if (g_capture_stats.count < kCaptureCapacity) {
        ++g_capture_stats.count;
    } else {
        ++g_capture_stats.drop_count;
    }

    ++g_capture_stats.total_written;
    g_capture_stats.latest_sequence = record.header.sequence;
}

} // namespace inf_esc_core::loop::outer::watchdog::capture::detail

extern "C" {

void inf_esc_core_watchdog_capture_api_rev_1() noexcept {}

void inf_esc_core_watchdog_capture_reset() noexcept {
    capture_detail::clear_capture();
}

void inf_esc_core_watchdog_capture_get_stats(capture_api::CaptureStats* out_stats) noexcept {
    if (!out_stats) {
        return;
    }
    *out_stats = g_capture_stats;
}

capture_api::u8 inf_esc_core_watchdog_capture_read(
    capture_api::u32 index,
    unified_state_api::UnifiedStateRecord* out_record) noexcept {
    if (!out_record) {
        return 0u;
    }
    if (index >= g_capture_stats.count) {
        return 0u;
    }

    const auto slot = (oldest_slot_index() + index) % kCaptureCapacity;
    *out_record = g_capture_records[slot];
    return 1u;
}

} // extern "C"
