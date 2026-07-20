#pragma once
/**
 * @file api_param_store.hpp
 * @brief Persistent parameter store — sparse (id, value) entries in flash.
 *
 * Holds only what the operator changed. A parameter that was never
 * written is absent, and keeps its compile-time default. Two things
 * follow from that, and both are the point of the design:
 *
 *   - Adding a parameter does not invalidate an existing store.
 *   - Boot cost scales with what was changed, not with how many
 *     parameters exist.
 *
 * APPEND-ONLY PAGE RING, and the running application never erases.
 * An entry is 8 bytes and is appended to the active page; superseding a
 * value appends a newer entry for the same id, and clearing the store
 * appends a marker that voids everything before it. On load the last
 * valid entry for an id wins.
 *
 * Erasing happens at boot and nowhere else. It is the moment the stored
 * values are most exposed — a power cut mid-erase loses everything the
 * operator saved — and on a track power cuts are routine. At boot there
 * is nothing at stake yet and no motor turning, so reclaiming space
 * belongs there. If the active page fills while running, a save is
 * refused rather than making room; the next boot reclaims it.
 *
 * Flash access is delegated to weak board hooks. With no board hooks
 * linked the store reports an unavailable region and every operation is
 * a safe no-op — which is what host builds and boards with no reserved
 * region get.
 *
 * RAM cost is a small fixed state block; the store never mirrors its
 * contents in RAM.
 *
 * [placeholder-version: api_param_store.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::param {

using base::u16;
using base::u32;
using base::u8;

/** Format revision written into each page header. */
static constexpr u32 kParamStoreFormatRevision = 1u;

/** Page header magic, "PSTR" little-endian. */
static constexpr u32 kParamStorePageMagic = 0x52545350u;

/**
 * @brief One stored value. 8 bytes, 4-byte aligned.
 *
 * `check` is a truncated FNV-1a over id and value. An erased flash word
 * reads as 0xFFFF, so that value is never emitted as a valid check —
 * scanning stops at the first slot that does not validate, which is
 * also how a torn write from a power cut is contained.
 */
struct ParamStoreEntry {
    u32 value;
    u16 id;
    u16 check;
};

static_assert(sizeof(ParamStoreEntry) == 8, "ParamStoreEntry is a flash format; size is fixed");
static_assert(alignof(ParamStoreEntry) == 4, "ParamStoreEntry must be 4-byte aligned for flash programming");

/** Page header. 16 bytes, matching the flash-word granularity. */
struct ParamStorePageHeader {
    u32 magic;
    u32 format_revision;
    u32 page_seq;
    u32 reserved;
};

static_assert(sizeof(ParamStorePageHeader) == 16, "ParamStorePageHeader is a flash format; size is fixed");

} // namespace inf_esc_core::param

extern "C" {

// ---------------------------------------------------------------------
// Board flash hooks. Weak defaults describe a board with no region.
// ---------------------------------------------------------------------

/** @return Size of the reserved region in bytes. Weak default: 0. */
inf_esc_core::base::u32 inf_esc_core_param_store_flash_region_bytes() noexcept;

/** @return Erase page size in bytes. Weak default: 0. */
inf_esc_core::base::u32 inf_esc_core_param_store_flash_page_bytes() noexcept;

/** @return 1 on success. Offsets are relative to the region base. */
inf_esc_core::base::u8 inf_esc_core_param_store_flash_read(
    inf_esc_core::base::u32 offset, void* out, inf_esc_core::base::u32 bytes) noexcept;

/** @return 1 on success. Programs into already-erased flash. */
inf_esc_core::base::u8 inf_esc_core_param_store_flash_program(
    inf_esc_core::base::u32 offset, const void* data, inf_esc_core::base::u32 bytes) noexcept;

/** @return 1 on success. @p page is a region-relative page index. */
inf_esc_core::base::u8 inf_esc_core_param_store_flash_erase_page(
    inf_esc_core::base::u32 page) noexcept;

// ---------------------------------------------------------------------
// Store
// ---------------------------------------------------------------------

/** @return 1 when a usable region is present, 0 otherwise. */
inf_esc_core::base::u8 inf_esc_core_param_store_available() noexcept;

/**
 * @brief Apply every stored value through the parameter channel.
 *
 * Each entry goes through the same enforcement the wire path uses, so a
 * value that a narrowed build no longer permits is refused rather than
 * restored. Refused entries are counted, not fatal: a store written by
 * a more permissive build must not prevent boot.
 *
 * @param out_applied  Optional count of entries applied.
 * @param out_refused  Optional count of entries refused.
 * @return 1 when the region was readable, 0 when unavailable.
 *
 * Runs once at init, before the first inner tick.
 */
inf_esc_core::base::u8 inf_esc_core_param_store_load(
    inf_esc_core::base::u16* out_applied, inf_esc_core::base::u16* out_refused) noexcept;

/**
 * @brief Append one value to the store.
 * @return 1 on success, 0 when unavailable or the write failed.
 */
inf_esc_core::base::u8 inf_esc_core_param_store_save_one(
    inf_esc_core::base::u16 id, inf_esc_core::base::u32 value) noexcept;

/**
 * @brief Reclaim space so subsequent saves are plain appends.
 *
 * This is the only operation that erases, and it is called from the boot
 * load. Nothing at runtime calls it: a save that finds the page full is
 * refused instead, because erasing while the board is in service risks
 * the very values it is meant to keep.
 *
 * The entry point is public so a caller that knows the board is idle can
 * reclaim on its own schedule.
 *
 * Idempotent and cheap when there is already room.
 *
 * @return 1 when the store is ready to take an entry, 0 otherwise.
 */
inf_esc_core::base::u8 inf_esc_core_param_store_prepare() noexcept;

/**
 * @brief Void every stored value, restoring compile-time defaults on the
 *        next boot.
 *
 * Appends a marker rather than erasing. The old entries stay in flash
 * until boot reclaims the page; they are simply no longer read.
 *
 * @return 1 on success, 0 when unavailable or the marker could not be
 *         written.
 */
inf_esc_core::base::u8 inf_esc_core_param_store_clear() noexcept;

} // extern "C"
