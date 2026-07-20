/**
 * @file param_store.cpp
 * @brief Append-only sparse parameter store over a flash page ring.
 *
 * Layout of the reserved region:
 *
 *   page 0..N-1, each: [ParamStorePageHeader 16 B][ParamStoreEntry 8 B]...
 *
 * Exactly one page is active at a time — the one carrying the highest
 * `page_seq`. Writes append to it. When it fills, the surviving values
 * (last entry wins per id) are compacted into the next page with
 * `page_seq + 1` and the old page is erased, so a power cut during
 * compaction leaves the previous page intact and still highest-but-one.
 *
 * A region of a single page still works: compaction then targets the
 * same page, which means the old copy is erased before the new one is
 * written. That window is unavoidable with one page and is the reason a
 * two-page region is the recommended minimum.
 *
 * [placeholder-version: src/param/param_store.cpp v1]
 */

#include <inf_esc_core/param/api_param_store.hpp>

#include <inf_esc_core/init_registry/api_init_registry.hpp>
#include <inf_esc_core/param/api_param_channel.hpp>

#include <cstring>

namespace {

namespace store_ns = inf_esc_core::param;
namespace param_api = inf_esc_core::param::api;

using inf_esc_core::base::u16;
using inf_esc_core::base::u32;
using inf_esc_core::base::u8;

constexpr u32 kHeaderBytes = static_cast<u32>(sizeof(store_ns::ParamStorePageHeader));
constexpr u32 kEntryBytes = static_cast<u32>(sizeof(store_ns::ParamStoreEntry));
constexpr u16 kErasedCheck = 0xFFFFu;

// Reserved id meaning "everything before this is void". Parameter ids
// start at 0x0010, so zero can never collide with a real one. Clearing
// the store appends one of these instead of erasing: the data a track
// stop must survive is never put at risk to throw it away.
constexpr u16 kTombstoneId = 0x0000u;

/** Truncated FNV-1a over the entry payload. Never returns the erased pattern. */
u16 entry_check(u16 id, u32 value) noexcept {
    u32 h = 2166136261u;
    const u8 bytes[6] = {
        static_cast<u8>(value & 0xFFu),         static_cast<u8>((value >> 8) & 0xFFu),
        static_cast<u8>((value >> 16) & 0xFFu), static_cast<u8>((value >> 24) & 0xFFu),
        static_cast<u8>(id & 0xFFu),            static_cast<u8>((id >> 8) & 0xFFu)};
    for (u8 b : bytes) {
        h ^= b;
        h *= 16777619u;
    }
    const u16 c = static_cast<u16>((h ^ (h >> 16)) & 0xFFFFu);
    return (c == kErasedCheck) ? static_cast<u16>(kErasedCheck - 1u) : c;
}

u32 region_bytes() noexcept { return inf_esc_core_param_store_flash_region_bytes(); }
u32 page_bytes() noexcept { return inf_esc_core_param_store_flash_page_bytes(); }

bool geometry_ready() noexcept {
    const u32 region = region_bytes();
    const u32 page = page_bytes();
    if (region == 0u || page == 0u) {
        return false;
    }
    if (page <= kHeaderBytes + kEntryBytes) {
        return false;
    }
    return (region >= page) && ((region % page) == 0u);
}

u32 page_count() noexcept { return region_bytes() / page_bytes(); }

u32 entries_per_page() noexcept { return (page_bytes() - kHeaderBytes) / kEntryBytes; }

u32 page_offset(u32 page) noexcept { return page * page_bytes(); }

bool read_header(u32 page, store_ns::ParamStorePageHeader* out) noexcept {
    return inf_esc_core_param_store_flash_read(page_offset(page), out, kHeaderBytes) == 1u;
}

bool header_valid(const store_ns::ParamStorePageHeader& h) noexcept {
    return h.magic == store_ns::kParamStorePageMagic &&
           h.format_revision == store_ns::kParamStoreFormatRevision;
}

/**
 * @brief Locate the active page.
 * @return true when one was found; false when the region holds no valid page.
 */
bool find_active_page(u32* out_page, u32* out_seq) noexcept {
    bool found = false;
    u32 best_page = 0u;
    u32 best_seq = 0u;
    const u32 pages = page_count();
    for (u32 p = 0u; p < pages; ++p) {
        store_ns::ParamStorePageHeader h{};
        if (!read_header(p, &h) || !header_valid(h)) {
            continue;
        }
        if (!found || h.page_seq > best_seq) {
            found = true;
            best_page = p;
            best_seq = h.page_seq;
        }
    }
    if (found) {
        *out_page = best_page;
        *out_seq = best_seq;
    }
    return found;
}

bool read_entry(u32 page, u32 index, store_ns::ParamStoreEntry* out) noexcept {
    const u32 off = page_offset(page) + kHeaderBytes + (index * kEntryBytes);
    return inf_esc_core_param_store_flash_read(off, out, kEntryBytes) == 1u;
}

/** @return Number of valid entries at the head of @p page. */
u32 live_entry_count(u32 page) noexcept {
    const u32 cap = entries_per_page();
    for (u32 i = 0u; i < cap; ++i) {
        store_ns::ParamStoreEntry e{};
        if (!read_entry(page, i, &e) || e.check != entry_check(e.id, e.value)) {
            return i;
        }
    }
    return cap;
}

/**
 * @brief Index of the first entry still in force.
 *
 * Everything at or before the last tombstone was discarded by a reset.
 * The entries stay in flash until boot reclaims the page; they are just
 * not read.
 */
u32 first_live_index(u32 page, u32 count) noexcept {
    u32 first = 0u;
    for (u32 i = 0u; i < count; ++i) {
        store_ns::ParamStoreEntry e{};
        if (read_entry(page, i, &e) && e.id == kTombstoneId) {
            first = i + 1u;
        }
    }
    return first;
}

bool init_page(u32 page, u32 seq) noexcept {
    if (inf_esc_core_param_store_flash_erase_page(page) != 1u) {
        return false;
    }
    store_ns::ParamStorePageHeader h{};
    h.magic = store_ns::kParamStorePageMagic;
    h.format_revision = store_ns::kParamStoreFormatRevision;
    h.page_seq = seq;
    h.reserved = 0u;
    return inf_esc_core_param_store_flash_program(page_offset(page), &h, kHeaderBytes) == 1u;
}

bool append_entry(u32 page, u32 index, u16 id, u32 value) noexcept {
    store_ns::ParamStoreEntry e{};
    e.value = value;
    e.id = id;
    e.check = entry_check(id, value);
    const u32 off = page_offset(page) + kHeaderBytes + (index * kEntryBytes);
    return inf_esc_core_param_store_flash_program(off, &e, kEntryBytes) == 1u;
}

/**
 * @brief Whether @p id already appears later than @p index in @p page.
 *
 * Used by compaction to keep only the newest entry per id without
 * needing a RAM table of ids.
 */
bool superseded_later(u32 page, u32 index, u32 count, u16 id) noexcept {
    for (u32 j = index + 1u; j < count; ++j) {
        store_ns::ParamStoreEntry e{};
        if (read_entry(page, j, &e) && e.id == id) {
            return true;
        }
    }
    return false;
}

// Slots kept free so an ordinary save is always a plain append. The
// reserve is sized so a whole batch of writes from one channel command
// fits without tripping compaction midway; the store then tidies up
// afterwards, while the caller is still in the stopped window.
constexpr u32 kHeadroomSlots = 8u;

/**
 * @brief Compact the active page into the next one.
 * @return The new active page index, or the old one when compaction failed.
 */
bool compact(u32 from_page, u32 from_seq, u32* out_page) noexcept {
    const u32 pages = page_count();
    const u32 to_page = (pages > 1u) ? ((from_page + 1u) % pages) : from_page;
    const u32 count = live_entry_count(from_page);

    // With more than one page the source stays readable until the new
    // page is complete, so a power cut mid-compaction loses nothing.
    if (!init_page(to_page, from_seq + 1u)) {
        return false;
    }

    u32 written = 0u;
    const u32 first = first_live_index(from_page, count);
    for (u32 i = first; i < count; ++i) {
        store_ns::ParamStoreEntry e{};
        if (!read_entry(from_page, i, &e)) {
            break;
        }
        if (e.id == kTombstoneId) {
            continue;
        }
        if (superseded_later(from_page, i, count, e.id)) {
            continue;
        }
        if (!append_entry(to_page, written, e.id, e.value)) {
            return false;
        }
        ++written;
    }

    if (pages > 1u && to_page != from_page) {
        // Best-effort: a failed erase leaves a stale lower-seq page,
        // which the active-page search already ignores.
        (void)inf_esc_core_param_store_flash_erase_page(from_page);
    }

    *out_page = to_page;
    return true;
}

/**
 * @brief Make sure the next save is a plain append.
 *
 * Called at the end of every operation that touches the store, i.e.
 * while the caller is already stopped and powered. Doing the erase here
 * rather than on the save that happens to find the page full is the
 * whole point: the expensive operation stops being a surprise that can
 * land at any moment and becomes housekeeping done at a chosen one.
 *
 * @return true when there is room for at least one more entry.
 */
bool ensure_headroom() noexcept {
    if (!geometry_ready()) {
        return false;
    }

    u32 page = 0u;
    u32 seq = 0u;
    if (!find_active_page(&page, &seq)) {
        // A blank region: lay down the first page now so the first save
        // does not pay for it either.
        return init_page(0u, 1u);
    }

    const u32 cap = entries_per_page();
    const u32 used = live_entry_count(page);
    const u32 reserve = (cap > kHeadroomSlots) ? kHeadroomSlots : 1u;
    if (used + reserve <= cap) {
        return true;
    }

    u32 compacted_page = page;
    if (!compact(page, seq, &compacted_page)) {
        return false;
    }
    return live_entry_count(compacted_page) < cap;
}

} // namespace

extern "C" {

[[gnu::weak]] u32 inf_esc_core_param_store_flash_region_bytes() noexcept { return 0u; }
[[gnu::weak]] u32 inf_esc_core_param_store_flash_page_bytes() noexcept { return 0u; }
[[gnu::weak]] u8 inf_esc_core_param_store_flash_read(u32, void*, u32) noexcept { return 0u; }
[[gnu::weak]] u8 inf_esc_core_param_store_flash_program(u32, const void*, u32) noexcept { return 0u; }
[[gnu::weak]] u8 inf_esc_core_param_store_flash_erase_page(u32) noexcept { return 0u; }

u8 inf_esc_core_param_store_available() noexcept { return geometry_ready() ? 1u : 0u; }

u8 inf_esc_core_param_store_load(u16* out_applied, u16* out_refused) noexcept {
    if (out_applied != nullptr) {
        *out_applied = 0u;
    }
    if (out_refused != nullptr) {
        *out_refused = 0u;
    }
    if (!geometry_ready()) {
        return 0u;
    }

    u32 page = 0u;
    u32 seq = 0u;
    if (!find_active_page(&page, &seq)) {
        // A blank region is not a failure; it means nothing was ever saved.
        return 1u;
    }

    const u32 count = live_entry_count(page);
    const u32 first = first_live_index(page, count);
    for (u32 i = first; i < count; ++i) {
        store_ns::ParamStoreEntry e{};
        if (!read_entry(page, i, &e)) {
            break;
        }
        if (e.id == kTombstoneId) {
            continue;
        }
        // Last entry wins: skip this one if the same id appears later.
        if (superseded_later(page, i, count, e.id)) {
            continue;
        }
        const u16 result = inf_esc_core_param_channel_apply_one(e.id, e.value);
        if (result == param_api::kParamResultOk) {
            if (out_applied != nullptr) {
                ++(*out_applied);
            }
        } else if (out_refused != nullptr) {
            ++(*out_refused);
        }
    }

    // Boot is the ideal moment: stopped, powered, nothing waiting on us.
    // Leaving the store ready here means the first save of the session
    // is a plain append even if the previous session left a full page.
    (void)ensure_headroom();
    return 1u;
}

u8 inf_esc_core_param_store_save_one(u16 id, u32 value) noexcept {
    if (!geometry_ready()) {
        return 0u;
    }

    u32 page = 0u;
    u32 seq = 0u;
    if (!find_active_page(&page, &seq)) {
        if (!init_page(0u, 1u)) {
            return 0u;
        }
        page = 0u;
    }

    const u32 used = live_entry_count(page);
    if (used >= entries_per_page()) {
        // Out of room. Refuse rather than erase: erasing is the moment
        // the stored values are most exposed, and a power cut during it
        // loses everything the operator has saved. Reclaiming space is
        // boot's job, where nothing is at stake yet.
        return 0u;
    }

    return append_entry(page, used, id, value) ? 1u : 0u;
}

u8 inf_esc_core_param_store_prepare() noexcept {
    return ensure_headroom() ? 1u : 0u;
}

u8 inf_esc_core_param_store_clear() noexcept {
    if (!geometry_ready()) {
        return 0u;
    }

    u32 page = 0u;
    u32 seq = 0u;
    if (!find_active_page(&page, &seq)) {
        // Nothing was ever stored, so there is nothing to void.
        return 1u;
    }

    const u32 count = live_entry_count(page);
    if (first_live_index(page, count) == count) {
        return 1u; // already cleared
    }
    if (count >= entries_per_page()) {
        return 0u; // no room for the marker; boot will reclaim the page
    }
    return append_entry(page, count, kTombstoneId, 0u) ? 1u : 0u;
}

} // extern "C"

// Boot-time restore. Priority 80 places this after the runtime-config
// publisher (70) has seeded the compile-time defaults, so stored values
// are applied on top of a fully initialised baseline rather than into
// an empty one.
//
// A board with no reserved region links the weak flash hooks, the load
// reports unavailable, and init still succeeds — an absent store is a
// valid configuration, not a boot fault.
namespace {

::inf_esc_core::init_registry::InitStatus param_store_load_init_v2() noexcept {
    (void)inf_esc_core_param_store_load(nullptr, nullptr);
    return ::inf_esc_core::init_registry::InitStatus::kOk;
}

} // namespace

INF_ESC_REGISTER_INIT_V2_PRIO(
    param_store_load_core,
    &param_store_load_init_v2,
    nullptr,
    ::inf_esc_core::init_registry::EntryKind::kCoreInit,
    /* capability_atom_id */ 0x4010u,
    /* exec_priority      */ 80u);
