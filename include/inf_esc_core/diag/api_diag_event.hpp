#pragma once
/**
 * @file api_diag_event.hpp
 * @brief Firmware-domain diagnostic emit entry point.
 *
 * The one call the running firmware (Core modules, Engine overlay, and board
 * error/warning paths routed through them) uses to report a diagnostic code.
 * It packs the code into the shared observability EVENT lane; the outer-loop
 * watchdog drains that lane to the persistent firmware store, and the CLI
 * reads it back and names the code via the unified table.
 *
 * This is the firmware-domain counterpart to the boot store's
 * inf_esc_core_boot_diag_record: BOOT codes go to the standalone boot store,
 * FIRMWARE codes (band 0x10..0xEF) go through here into the observability ring.
 *
 * Compile gating: the emitter fans severity out to the fixed PSR-3 levels so
 * INF_ESC_LOG's compile-time ceiling still strips call sites — a fatal-only
 * build keeps only the fatal path; a debug build (log:compile_full) keeps all.
 *
 * [placeholder-version: api_diag_event.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::diag {

using base::u8;
using base::u16;
using base::u32;

/// Severity of a firmware diagnostic (shared ordering with the boot store).
enum : u8 {
    kDiagSevInfo     = 0u,
    kDiagSevWarning  = 1u,
    kDiagSevCritical = 2u,
    kDiagSevFatal    = 3u
};

/**
 * @brief EVENT-lane payload carrying a diagnostic code. 8 bytes — fits every
 * observability slot size after the 16-byte envelope. Wire-stable; the CLI
 * parses this straight out of the drained ring / firmware store.
 */
struct DiagEventPayload {
    u16 code;     ///< Diagnostic code (firmware band, 0xMMCC).
    u8  severity; ///< kDiagSev* value.
    u8  band;     ///< Module band (code >> 8), duplicated for quick grouping.
    u32 context;  ///< Auxiliary datum (measurement / register / value).
};

static_assert(sizeof(DiagEventPayload) == 8u,
              "DiagEventPayload wire size must be 8 bytes; bump rev symbol on change.");
static_assert(alignof(DiagEventPayload) == 4u,
              "DiagEventPayload must be 4-byte aligned.");

/// Source id stamped on diag EVENT records (marks the diag emitter).
static constexpr u16 kDiagEventSourceId = 0x00D1u;

} // namespace inf_esc_core::diag

extern "C" {

/// Linker-pinned revision gate.
void inf_esc_core_diag_event_rev_1() noexcept;

/**
 * @brief Emit a firmware diagnostic code into the observability EVENT lane.
 *
 * Maps severity to a PSR-3 level (info=200, warning=300, critical=500,
 * fatal=600) and logs a DiagEventPayload. Subject to the active compile
 * ceiling and runtime filter, so a silent build drops it and a debug build
 * keeps it. Safe on any loop; non-blocking, drop-on-overflow.
 */
void inf_esc_core_diag_emit(
    inf_esc_core::base::u16 code,
    inf_esc_core::base::u8 severity,
    inf_esc_core::base::u32 context) noexcept;

} // extern "C"
