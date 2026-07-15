#pragma once
/**
 * @file api_diag_codes.hpp
 * @brief Canonical workspace-wide diagnostic code table (the one conversion
 *        table every layer reconciles to).
 *
 * ONE table, two ownership domains:
 *
 *   - BOOT domain  (band 0x01..0x0F): owned by reset / bootstrap / bootloader
 *     / early board bring-up. These codes are recorded and read back by the
 *     boot unit ALONE. The boot unit must stay able to report them even when
 *     the application firmware is missing, incomplete, or hung, so nothing in
 *     this header depends on anything beyond <inf_esc_core/base/types.hpp>.
 *
 *   - FIRMWARE domain (band 0x10..0xEF): owned by the running application —
 *     Core modules use bands 0x10..0x4F; the Engine overlay extends the same
 *     space in bands 0x50..0xEF (see the Engine diag extension header). The
 *     0xF0..0xFF bands are reserved for external / integrator extensions.
 *
 * Code shape: u16 packed as 0xMMCC where MM is the module/subsystem band and
 * CC is the specific code within that band (band 0 code 0 == kDiagOk). The
 * hex banding makes the owning subsystem readable at a glance while the value
 * crosses the C-ABI and the wire as a plain 2-byte integer — no strings on the
 * device, no per-message allocation.
 *
 * C-ABI is the source of truth. The host tooling (Rust CLI) mirrors this table
 * from the generated artifact and a parity test fails the build if they drift.
 *
 * A single resolver — inf_esc_core_diag_code_name — names every code in the
 * whole table: it covers the boot + Core bands directly and folds in the
 * Engine bands through a weak extension hook, so callers have one entry point
 * regardless of which overlay is linked.
 *
 * [placeholder-version: api_diag_codes.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::diag {

using base::u8;
using base::u16;

// ---------------------------------------------------------------------------
// Band layout. MM = code >> 8.
// ---------------------------------------------------------------------------

enum : u8 {
    kBandGeneral        = 0x00u, ///< Cross-cutting (kDiagOk lives here).

    // BOOT domain — self-contained, readable without firmware.
    kBandBootReset      = 0x01u, ///< Reset entry / clock / vector table.
    kBandBootstrap      = 0x02u, ///< Bootstrap phase sequencing.
    kBandBootloader     = 0x03u, ///< Image verify / flash / transport / identity.
    kBandBootBoard      = 0x04u, ///< Early board bring-up at boot.

    // FIRMWARE domain (Core) — application running.
    kBandInitRegistry   = 0x10u, ///< Init/capability registry.
    kBandSafety         = 0x11u, ///< Safety events / latch.
    kBandAdcInput       = 0x12u, ///< ADC acquisition.
    kBandMotorInput     = 0x13u, ///< Throttle input decode.
    kBandMotorSensors   = 0x14u, ///< Rotor sensing / observer.
    kBandMotorCommutation = 0x15u, ///< Commutation scheme.
    kBandMotorControl   = 0x16u, ///< Control loop.
    kBandMotorActuation = 0x17u, ///< Modulation / apply-actuation.
    kBandWatchdog       = 0x18u, ///< Outer-loop watchdog.
    kBandObservability  = 0x19u, ///< The log ring itself.

    // Domain boundaries (inclusive band ids).
    kBootBandFirst      = 0x01u,
    kBootBandLast       = 0x0Fu,
    kFirmwareBandFirst  = 0x10u,
    kFirmwareBandLast   = 0xEFu,
    kExternalBandFirst  = 0xF0u
};

/**
 * @brief The one code list. X(name, value, text) — the enum, the string
 *        table, and the generated host mirror all expand from this list.
 *
 * Grouped by band. Boot bands come first so the boot domain reads as a unit.
 * Values are 0xMMCC; keep CC monotonic within a band and never renumber an
 * existing entry (the value is the wire contract).
 */
#define INF_ESC_DIAG_CODE_LIST(X)                                                       \
    /* ---- general ---- */                                                             \
    X(kDiagOk,                        0x0000u, "ok")                                     \
    /* ---- BOOT: reset (0x01) ---- */                                                  \
    X(kDiagBootResetUnknownSource,    0x0101u, "boot: unexpected reset source")         \
    X(kDiagBootClockInitFailed,       0x0102u, "boot: system clock init failed")        \
    X(kDiagBootVectorRelocateFailed,  0x0103u, "boot: vector table relocation failed")  \
    X(kDiagBootSramInitFailed,        0x0104u, "boot: SRAM/BSS init failed")            \
    /* ---- BOOT: bootstrap (0x02) ---- */                                             \
    X(kDiagBootstrapPhaseTimeout,     0x0201u, "bootstrap: phase did not complete")     \
    X(kDiagBootstrapContractInvalid,  0x0202u, "bootstrap: contract validation failed") \
    X(kDiagBootstrapLaneMismatch,     0x0203u, "bootstrap: board lane mismatch")        \
    /* ---- BOOT: bootloader (0x03) ---- */                                            \
    X(kDiagBootloaderImageAbsent,     0x0301u, "bootloader: no application image")      \
    X(kDiagBootloaderImageCrcBad,     0x0302u, "bootloader: image CRC mismatch")        \
    X(kDiagBootloaderImageTooLarge,   0x0303u, "bootloader: image exceeds slot")        \
    X(kDiagBootloaderFlashEraseFailed,0x0304u, "bootloader: flash erase failed")        \
    X(kDiagBootloaderFlashWriteFailed,0x0305u, "bootloader: flash write failed")        \
    X(kDiagBootloaderIdentityMissing, 0x0306u, "bootloader: device identity required")  \
    X(kDiagBootloaderTransportDown,   0x0307u, "bootloader: transport unavailable")     \
    X(kDiagBootloaderJumpUnverified,  0x0308u, "bootloader: jump to unverified image")  \
    /* ---- BOOT: early board (0x04) ---- */                                           \
    X(kDiagBootBoardRegUnresponsive,  0x0401u, "boot: board register unresponsive")     \
    X(kDiagBootBoardClockTreeBad,     0x0402u, "boot: board clock tree misconfigured")  \
    /* ---- FIRMWARE: init registry (0x10) ---- */                                     \
    X(kDiagInitEntryHardwareFault,    0x1001u, "init: entry reported hardware fault")   \
    X(kDiagInitEntryAbiMismatch,      0x1002u, "init: entry reported ABI mismatch")     \
    X(kDiagInitEntryMisconfigured,    0x1003u, "init: entry reported misconfiguration") \
    X(kDiagInitDispatchOverflow,      0x1004u, "init: dispatch table overflow")         \
    /* ---- FIRMWARE: safety (0x11) ---- */                                            \
    X(kDiagSafetyLatchCutoff,         0x1101u, "safety: output cut off by latch")       \
    X(kDiagSafetyLatchDerate,         0x1102u, "safety: output derated by latch")       \
    X(kDiagSafetyOverTemperature,     0x1103u, "safety: over-temperature")              \
    X(kDiagSafetyOverCurrent,         0x1104u, "safety: over-current")                  \
    X(kDiagSafetyUnderVoltage,        0x1105u, "safety: under-voltage")                 \
    X(kDiagSafetyOverVoltage,         0x1106u, "safety: over-voltage")                  \
    /* ---- FIRMWARE: adc input (0x12) ---- */                                         \
    X(kDiagAdcChannelUnavailable,     0x1201u, "adc: channel unavailable")              \
    X(kDiagAdcSampleStale,            0x1202u, "adc: sample stale")                     \
    /* ---- FIRMWARE: motor input (0x13) ---- */                                       \
    X(kDiagInputSignalLost,           0x1301u, "input: throttle signal lost")           \
    X(kDiagInputOutOfRange,           0x1302u, "input: throttle out of range")          \
    /* ---- FIRMWARE: motor sensors (0x14) ---- */                                     \
    X(kDiagSensorsSectorInvalid,      0x1401u, "sensors: invalid rotor sector")         \
    X(kDiagSensorsSnapshotStale,      0x1402u, "sensors: rotor snapshot stale")         \
    X(kDiagSensorsSnapshotFallback,   0x1403u, "sensors: fell back to last snapshot")   \
    /* ---- FIRMWARE: commutation (0x15) ---- */                                       \
    X(kDiagCommutationSyncLost,       0x1501u, "commutation: sync lost")                \
    /* ---- FIRMWARE: control (0x16) ---- */                                           \
    X(kDiagControlSaturated,          0x1601u, "control: output saturated")             \
    /* ---- FIRMWARE: actuation (0x17) ---- */                                         \
    X(kDiagActuationFloating,         0x1701u, "actuation: phases floating (safe)")     \
    /* ---- FIRMWARE: watchdog (0x18) ---- */                                          \
    X(kDiagWatchdogTickOverrun,       0x1801u, "watchdog: inner tick budget overrun")   \
    X(kDiagWatchdogResetOccurred,     0x1802u, "watchdog: hardware watchdog reset")      \
    /* ---- FIRMWARE: observability (0x19) ---- */                                     \
    X(kDiagObservabilityRingOverflow, 0x1901u, "observability: log ring overflowed")

/**
 * @brief Every diagnostic code, expanded from INF_ESC_DIAG_CODE_LIST.
 */
enum : u16 {
#define INF_ESC_DIAG_X(name, value, text) name = value,
    INF_ESC_DIAG_CODE_LIST(INF_ESC_DIAG_X)
#undef INF_ESC_DIAG_X
};

/**
 * @brief Band id of a code (the MM byte).
 */
constexpr u8 code_band(u16 code) noexcept {
    return static_cast<u8>(code >> 8);
}

/**
 * @brief True when the code belongs to the self-contained BOOT domain.
 */
constexpr bool code_is_boot(u16 code) noexcept {
    const u8 band = code_band(code);
    return band >= kBootBandFirst && band <= kBootBandLast;
}

/**
 * @brief True when the code belongs to the running-firmware domain.
 */
constexpr bool code_is_firmware(u16 code) noexcept {
    const u8 band = code_band(code);
    return band >= kFirmwareBandFirst && band <= kFirmwareBandLast;
}

} // namespace inf_esc_core::diag

// ---------------------------------------------------------------------------
// C-linkage resolver ABI. One entry point names the entire table.
// ---------------------------------------------------------------------------

extern "C" {

/**
 * @brief Linker-pinned revision gate. Bump the suffix on any breaking change
 *        to the code values or the resolver ABI.
 */
void inf_esc_core_diag_codes_rev_1() noexcept;

/**
 * @brief Resolve any diagnostic code to a short static English string.
 *
 * Covers the boot + Core bands directly; for codes outside them it consults
 * the weak Engine extension hook (see inf_esc_core_diag_code_name_extension).
 * Never returns null — unmapped codes resolve to "unknown".
 */
const char* inf_esc_core_diag_code_name(inf_esc_core::base::u16 code) noexcept;

/**
 * @brief Weak extension hook for overlays that own higher bands (Engine).
 *
 * Default (weak) implementation returns null so the resolver reports
 * "unknown". The Engine overlay provides a strong definition covering its
 * bands. Not called for boot/Core codes.
 */
const char* inf_esc_core_diag_code_name_extension(inf_esc_core::base::u16 code) noexcept;

/**
 * @brief Band id (MM byte) of a code — C-ABI mirror of diag::code_band.
 */
inf_esc_core::base::u8 inf_esc_core_diag_code_band(inf_esc_core::base::u16 code) noexcept;

/**
 * @brief 1 when the code is in the self-contained BOOT domain, else 0.
 */
inf_esc_core::base::u8 inf_esc_core_diag_code_is_boot(inf_esc_core::base::u16 code) noexcept;

} // extern "C"
