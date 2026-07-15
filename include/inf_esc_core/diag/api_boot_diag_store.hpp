#pragma once
/**
 * @file api_boot_diag_store.hpp
 * @brief Persistent BOOT-domain diagnostic store — the boot unit's own log.
 *
 * The boot unit is ALWAYS first on scene and must stand alone: it records its
 * diagnostics (boot-band codes 0x01..0x0F) into a dedicated persistent flash
 * region that survives a power cycle and is readable by the bootloader's own
 * transport even when the application firmware is missing, corrupt, or hung.
 *
 * This store is deliberately independent of the firmware observability ring:
 *   - separate flash region (boot-owned, never shared with the firmware log),
 *   - separate, minimal record format (12 bytes) with no ring/lane machinery,
 *   - dependency-light: nothing here needs anything beyond base types, so the
 *     bootloader can link it without pulling in a single firmware module.
 *
 * There are TWO boots in the workspace — one in Core (Standard lane) and one
 * in Engine (Performance lane). Both implement this same ABI over their own
 * flash region; the record format and the boot-band code space are shared.
 *
 * Overflow policy: drop-oldest. When the region is full the oldest record is
 * overwritten and the next surviving record carries kBootDiagFlagWrapped.
 *
 * Flash access is delegated to weak board hooks so this store stays board-
 * agnostic. With no board hooks linked the store degrades to RAM-only (host
 * tests, bring-up) — records are still recordable and readable within the
 * power cycle, just not persisted.
 *
 * [placeholder-version: api_boot_diag_store.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>

// Number of records held in the boot store (RAM ring == flash capacity).
// The debug posture reserves ~8 KB (680 * 12 B + 16 B header ≈ 8176 B) — a
// full Remora boot never fills that. Production keeps a lean 32-record ring.
#if !defined(INF_ESC_BOOT_DIAG_CAPACITY)
#  if defined(INF_ESC_DIAG_DEBUG) && (INF_ESC_DIAG_DEBUG + 0)
#    define INF_ESC_BOOT_DIAG_CAPACITY 680u
#  else
#    define INF_ESC_BOOT_DIAG_CAPACITY 32u
#  endif
#endif

namespace inf_esc_core::diag {

using base::u8;
using base::u16;
using base::u32;

/// Severity carried by a boot record (compact PSR-3-style ordering).
enum : u8 {
    kBootDiagInfo     = 0u,
    kBootDiagWarning  = 1u,
    kBootDiagCritical = 2u,
    kBootDiagFatal    = 3u
};

/// BootDiagRecord::flags bit positions.
enum : u8 {
    kBootDiagFlagWrapped  = (1u << 0), ///< At least one older record was dropped.
    kBootDiagFlagReplayed = (1u << 1)  ///< Loaded from flash after a reboot.
};

/**
 * @brief One boot diagnostic record. 12 bytes, 4-byte aligned — mirrors the
 * SafetyEvent footprint so the two are trivially cross-checkable.
 */
struct BootDiagRecord {
    u32 boot_seq;  ///< Power-on sequence this record was written in.
    u16 code;      ///< Diagnostic code (boot band, 0xMMCC).
    u8  severity;  ///< kBootDiag* severity.
    u8  flags;     ///< kBootDiagFlag* bits.
    u32 context;   ///< Auxiliary datum (address / register / value).
};

static_assert(sizeof(BootDiagRecord) == 12u,
              "BootDiagRecord wire size must be 12 bytes; bump rev symbol on change.");
static_assert(alignof(BootDiagRecord) == 4u,
              "BootDiagRecord must be 4-byte aligned.");

/**
 * @brief Persistent region header written ahead of the record array.
 * 16 bytes. magic + layout rev + record count + wrap counter + boot_seq.
 */
struct BootDiagStoreHeader {
    u32 magic;         ///< kBootDiagStoreMagic.
    u16 layout_rev;    ///< Store layout revision.
    u16 record_count;  ///< Valid records following the header (<= capacity).
    u32 wrap_count;    ///< Times the ring has wrapped (drop-oldest events).
    u32 boot_seq;      ///< Most recent power-on sequence.
};

static_assert(sizeof(BootDiagStoreHeader) == 16u,
              "BootDiagStoreHeader must be 16 bytes.");

static constexpr u32 kBootDiagStoreMagic = 0x42544442u; ///< 'BTDB'
static constexpr u16 kBootDiagLayoutRev  = 1u;
static constexpr u16 kBootDiagCapacity   = static_cast<u16>(INF_ESC_BOOT_DIAG_CAPACITY);

} // namespace inf_esc_core::diag

// ---------------------------------------------------------------------------
// C-linkage ABI. Callable from the bootloader with no firmware present.
// ---------------------------------------------------------------------------

extern "C" {

/// Linker-pinned revision gate.
void inf_esc_core_boot_diag_rev_1() noexcept;

/**
 * @brief Open the store at boot: load any persisted records from flash and
 * bump the power-on sequence. Idempotent; safe to call once per boot.
 */
void inf_esc_core_boot_diag_begin() noexcept;

/**
 * @brief Append a boot diagnostic (drop-oldest when full). Staged in RAM;
 * call inf_esc_core_boot_diag_flush to persist. `code` should be a boot-band
 * code (0x01..0x0F band); other bands are recorded as-is but belong in the
 * firmware store.
 */
void inf_esc_core_boot_diag_record(
    inf_esc_core::base::u16 code,
    inf_esc_core::base::u8 severity,
    inf_esc_core::base::u32 context) noexcept;

/// Number of records currently held (0..capacity).
inf_esc_core::base::u16 inf_esc_core_boot_diag_count() noexcept;

/**
 * @brief Read record by index; 0 == oldest held. Returns 1 on success, 0 when
 * the index is out of range.
 */
inf_esc_core::base::u8 inf_esc_core_boot_diag_read(
    inf_esc_core::base::u16 index,
    inf_esc_core::diag::BootDiagRecord* out) noexcept;

/// Number of drop-oldest wrap events since the region was cleared.
inf_esc_core::base::u32 inf_esc_core_boot_diag_wrap_count() noexcept;

/// Persist the staged records to the boot flash region (via board hooks).
void inf_esc_core_boot_diag_flush() noexcept;

/// Clear every record (RAM + flash region).
void inf_esc_core_boot_diag_clear() noexcept;

// --- Weak board flash hooks. Board overrides; defaults make it RAM-only. ---

/// Total bytes the board reserves for the boot store. 0 (weak default) => RAM-only.
inf_esc_core::base::u32 inf_esc_core_boot_diag_flash_region_bytes() noexcept;

/// Read `len` bytes at `offset` from the boot flash region. 1 on success.
inf_esc_core::base::u8 inf_esc_core_boot_diag_flash_read(
    inf_esc_core::base::u32 offset, void* dst,
    inf_esc_core::base::u32 len) noexcept;

/// Write `len` bytes at `offset` into the boot flash region. 1 on success.
inf_esc_core::base::u8 inf_esc_core_boot_diag_flash_write(
    inf_esc_core::base::u32 offset, const void* src,
    inf_esc_core::base::u32 len) noexcept;

/// Erase the boot flash region. 1 on success.
inf_esc_core::base::u8 inf_esc_core_boot_diag_flash_erase() noexcept;

} // extern "C"
