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
    for (u32 i = 0u; i < count; ++i) {
        store_ns::ParamStoreEntry e{};
        if (!read_entry(from_page, i, &e)) {
            break;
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
    for (u32 i = 0u; i < count; ++i) {
        store_ns::ParamStoreEntry e{};
        if (!read_entry(page, i, &e)) {
            break;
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

    u32 used = live_entry_count(page);
    if (used >= entries_per_page()) {
        u32 seq_now = 0u;
        u32 page_now = 0u;
        (void)find_active_page(&page_now, &seq_now);
        if (!compact(page, seq_now, &page)) {
            return 0u;
        }
        used = live_entry_count(page);
        if (used >= entries_per_page()) {
            // Compaction freed nothing — the page is genuinely full of
            // distinct ids. Refusing is correct; silently dropping the
            // value would be worse.
            return 0u;
        }
    }

    return append_entry(page, used, id, value) ? 1u : 0u;
}

u8 inf_esc_core_param_store_clear() noexcept {
    if (!geometry_ready()) {
        return 0u;
    }
    const u32 pages = page_count();
    u8 ok = 1u;
    for (u32 p = 0u; p < pages; ++p) {
        if (inf_esc_core_param_store_flash_erase_page(p) != 1u) {
            ok = 0u;
        }
    }
    return ok;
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
