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
 * FLASH-DIRECT PAGE RING — sized for a 16 KB-RAM part. Records are written
 * straight through to flash (a handful per boot), and reads come from flash.
 * RAM cost is a tiny fixed state block (~16 B) regardless of whether the
 * region is 1 page or 8 KB — the store never mirrors the whole log in RAM.
 *
 * The region is a ring of erase pages. Records append to the active page until
 * it fills; the store then recycles the next page (erase = drop-oldest at page
 * granularity) so a full store overwrites its oldest page rather than stalling.
 * Records are 12 bytes; a 2 KB page holds (2048-16)/12 = 169 of them.
 *
 * This store is independent of the firmware observability ring (separate flash
 * region, separate minimal format, dependency-light) so the bootloader links
 * it with no firmware module. There are TWO boots in the workspace — one in
 * Core (Standard lane) and one in Engine (Performance lane) — and both drive
 * this same ABI over their own region; the record format and the boot-band
 * code space are shared.
 *
 * Flash access is delegated to weak board hooks. With no board hooks linked
 * the store reports an empty region and every op is a safe no-op (host bring-
 * up, pure-host builds).
 *
 * [placeholder-version: api_boot_diag_store.hpp v2]
 */

#include <inf_esc_core/base/types.hpp>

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
    kBootDiagFlagWrapped  = (1u << 0), ///< An older page was dropped before this record.
    kBootDiagFlagReplayed = (1u << 1)  ///< Read back from a prior power cycle.
};

/**
 * @brief One boot diagnostic record. 12 bytes, 4-byte aligned so every field
 * lands on a flash-word-friendly boundary and the footprint matches SafetyEvent.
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
 * @brief 16-byte per-page header written once when a page is (re)opened.
 * Erased flash reads as 0xFF, so a page whose magic != kBootDiagPageMagic is
 * treated as empty.
 */
struct BootDiagPageHeader {
    u32 magic;      ///< kBootDiagPageMagic when the page is in use.
    u32 page_seq;   ///< Global monotonic page sequence (ring ordering).
    u32 boot_seq;   ///< Power-on sequence when the page was opened.
    u32 reserved;   ///< Reserved / padding.
};

static_assert(sizeof(BootDiagPageHeader) == 16u,
              "BootDiagPageHeader must be 16 bytes.");

static constexpr u32 kBootDiagPageMagic = 0x50445442u; ///< 'BTDP'
static constexpr u32 kBootDiagErasedWord = 0xFFFFFFFFu; ///< erased-flash sentinel

} // namespace inf_esc_core::diag

// ---------------------------------------------------------------------------
// C-linkage ABI. Callable from the bootloader with no firmware present.
// ---------------------------------------------------------------------------

extern "C" {

/// Linker-pinned revision gate.
void inf_esc_core_boot_diag_rev_1() noexcept;

/**
 * @brief Open the store at boot: scan the flash ring, locate the active page +
 * append point, and bump the power-on sequence. Idempotent per boot.
 */
void inf_esc_core_boot_diag_begin() noexcept;

/**
 * @brief Append a boot diagnostic, written straight through to flash. Recycles
 * the oldest page (drop-oldest) when the ring is full; the record then carries
 * kBootDiagFlagWrapped. `code` should be a boot-band code (0x01..0x0F band).
 */
void inf_esc_core_boot_diag_record(
    inf_esc_core::base::u16 code,
    inf_esc_core::base::u8 severity,
    inf_esc_core::base::u32 context) noexcept;

/// Number of records currently held across the ring (0..region capacity).
inf_esc_core::base::u16 inf_esc_core_boot_diag_count() noexcept;

/**
 * @brief Read record by logical index; 0 == oldest held. Returns 1 on success,
 * 0 when the index is out of range. Served from flash.
 */
inf_esc_core::base::u8 inf_esc_core_boot_diag_read(
    inf_esc_core::base::u16 index,
    inf_esc_core::diag::BootDiagRecord* out) noexcept;

/// Number of drop-oldest page-recycle events since the region was cleared.
inf_esc_core::base::u32 inf_esc_core_boot_diag_wrap_count() noexcept;

/// Erase the whole region (every page) and reset the store.
void inf_esc_core_boot_diag_clear() noexcept;

// --- Weak board flash hooks. Board overrides; defaults => empty/no-op. ------

/// Total bytes the board reserves for the boot store. 0 (weak default) => none.
inf_esc_core::base::u32 inf_esc_core_boot_diag_flash_region_bytes() noexcept;

/// Erase-page size in bytes (e.g. 2048 on AT32F421). Weak default 0 => none.
inf_esc_core::base::u32 inf_esc_core_boot_diag_flash_page_bytes() noexcept;

/// Read `len` bytes at `offset` (from region start). 1 on success.
inf_esc_core::base::u8 inf_esc_core_boot_diag_flash_read(
    inf_esc_core::base::u32 offset, void* dst,
    inf_esc_core::base::u32 len) noexcept;

/// Program `len` bytes at `offset` (append into erased flash; clear-bits only).
/// 1 on success.
inf_esc_core::base::u8 inf_esc_core_boot_diag_flash_program(
    inf_esc_core::base::u32 offset, const void* src,
    inf_esc_core::base::u32 len) noexcept;

/// Erase one page by index (0-based within the region). 1 on success.
inf_esc_core::base::u8 inf_esc_core_boot_diag_flash_erase_page(
    inf_esc_core::base::u32 page_index) noexcept;

} // extern "C"
