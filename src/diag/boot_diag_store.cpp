/*
 * @file boot_diag_store.cpp
 * @brief Flash-direct page-ring BOOT diagnostic store (write-through).
 *
 * Records append straight to flash so the log survives a power cycle with a
 * tiny fixed RAM footprint — the store never holds the whole log in RAM, which
 * matters on the 16 KB-RAM AT32F421. The region is a ring of erase pages; a
 * full ring recycles its oldest page (drop-oldest at page granularity).
 *
 * Erased flash reads as 0xFF. A page is "in use" when its header magic matches;
 * a record slot is "used" when its first word (boot_seq) is not the erased
 * sentinel. Pages are ordered by a monotonic page_seq so read-back is stable
 * regardless of which physical page is active.
 *
 * [placeholder-version: boot_diag_store.cpp v2]
 */

#include <inf_esc_core/diag/api_boot_diag_store.hpp>

#include <cstring>

namespace {

using inf_esc_core::base::u8;
using inf_esc_core::base::u16;
using inf_esc_core::base::u32;
using inf_esc_core::diag::BootDiagRecord;
using inf_esc_core::diag::BootDiagPageHeader;

constexpr u16 kMaxPages = 64u;
constexpr u32 kRecordBytes = 12u;
constexpr u32 kHeaderBytes = 16u;

struct State {
    bool begun;
    u32  boot_seq;
    u32  max_page_seq;
    u16  num_pages;
    u16  recs_per_page;
    u16  active_page;   ///< kNoPage when no page has been opened yet
    u16  active_slot;
    u32  wrap_count;
};

constexpr u16 kNoPage = 0xFFFFu;

State g{};

inline u32 page_off(u16 page) noexcept {
    return static_cast<u32>(page) * inf_esc_core_boot_diag_flash_page_bytes();
}

inline bool read_page_header(u16 page, BootDiagPageHeader* hdr) noexcept {
    return inf_esc_core_boot_diag_flash_read(page_off(page), hdr, sizeof(*hdr)) == 1u;
}

inline bool page_in_use(const BootDiagPageHeader& h) noexcept {
    return h.magic == inf_esc_core::diag::kBootDiagPageMagic;
}

inline bool read_record(u16 page, u16 slot, BootDiagRecord* rec) noexcept {
    const u32 off = page_off(page) + kHeaderBytes + static_cast<u32>(slot) * kRecordBytes;
    return inf_esc_core_boot_diag_flash_read(off, rec, sizeof(*rec)) == 1u;
}

inline bool slot_used(const BootDiagRecord& r) noexcept {
    return r.boot_seq != inf_esc_core::diag::kBootDiagErasedWord;
}

// Count valid (contiguous, appended) records in a page.
u16 page_valid_count(u16 page) noexcept {
    u16 n = 0u;
    for (u16 s = 0u; s < g.recs_per_page; ++s) {
        BootDiagRecord r{};
        if (!read_record(page, s, &r) || !slot_used(r)) {
            break;
        }
        ++n;
    }
    return n;
}

// Fill `order` with valid page indices sorted by ascending page_seq; return
// the count. Bounded by kMaxPages.
u16 ordered_pages(u16* order) noexcept {
    u32 seqs[kMaxPages];
    u16 n = 0u;
    for (u16 p = 0u; p < g.num_pages && n < kMaxPages; ++p) {
        BootDiagPageHeader h{};
        if (read_page_header(p, &h) && page_in_use(h)) {
            // insertion sort by page_seq
            u16 i = n;
            while (i > 0u && seqs[i - 1u] > h.page_seq) {
                seqs[i] = seqs[i - 1u];
                order[i] = order[i - 1u];
                --i;
            }
            seqs[i] = h.page_seq;
            order[i] = p;
            ++n;
        }
    }
    return n;
}

bool geometry_ready() noexcept {
    return g.num_pages > 0u && g.recs_per_page > 0u;
}

void load_geometry() noexcept {
    const u32 region = inf_esc_core_boot_diag_flash_region_bytes();
    const u32 page = inf_esc_core_boot_diag_flash_page_bytes();
    if (region == 0u || page <= kHeaderBytes) {
        g.num_pages = 0u;
        g.recs_per_page = 0u;
        return;
    }
    u32 pages = region / page;
    if (pages > kMaxPages) {
        pages = kMaxPages;
    }
    g.num_pages = static_cast<u16>(pages);
    g.recs_per_page = static_cast<u16>((page - kHeaderBytes) / kRecordBytes);
}

} // namespace

extern "C" {

// --- Weak board flash hooks: no region by default (host / bring-up). -------

[[gnu::weak]] u32 inf_esc_core_boot_diag_flash_region_bytes() noexcept { return 0u; }
[[gnu::weak]] u32 inf_esc_core_boot_diag_flash_page_bytes() noexcept { return 0u; }
[[gnu::weak]] u8  inf_esc_core_boot_diag_flash_read(u32, void*, u32) noexcept { return 0u; }
[[gnu::weak]] u8  inf_esc_core_boot_diag_flash_program(u32, const void*, u32) noexcept { return 0u; }
[[gnu::weak]] u8  inf_esc_core_boot_diag_flash_erase_page(u32) noexcept { return 0u; }

void inf_esc_core_boot_diag_rev_1() noexcept {}

void inf_esc_core_boot_diag_begin() noexcept {
    if (g.begun) {
        return;
    }
    std::memset(&g, 0, sizeof(g));
    g.begun = true;
    g.boot_seq = 1u;
    g.active_page = kNoPage;
    load_geometry();
    if (!geometry_ready()) {
        return;
    }

    // Find the active page (highest page_seq) and the ring's max seq.
    u16 active = kNoPage;
    u32 best_seq = 0u;
    for (u16 p = 0u; p < g.num_pages; ++p) {
        BootDiagPageHeader h{};
        if (read_page_header(p, &h) && page_in_use(h)) {
            if (h.page_seq > g.max_page_seq) {
                g.max_page_seq = h.page_seq;
            }
            if (active == kNoPage || h.page_seq > best_seq) {
                best_seq = h.page_seq;
                active = p;
            }
        }
    }

    if (active != kNoPage) {
        g.active_page = active;
        g.active_slot = page_valid_count(active);
        // Newest record sets the next boot sequence.
        if (g.active_slot > 0u) {
            BootDiagRecord r{};
            if (read_record(active, static_cast<u16>(g.active_slot - 1u), &r)) {
                g.boot_seq = r.boot_seq + 1u;
            }
        }
    }
    // Drop-oldest events already logged in flash = pages opened beyond the ring.
    g.wrap_count = (g.max_page_seq > g.num_pages)
                       ? (g.max_page_seq - g.num_pages) : 0u;
}

void inf_esc_core_boot_diag_record(u16 code, u8 severity, u32 context) noexcept {
    if (!g.begun) {
        inf_esc_core_boot_diag_begin();
    }
    if (!geometry_ready()) {
        return;
    }

    bool wrapped = false;
    if (g.active_page == kNoPage || g.active_slot >= g.recs_per_page) {
        const u16 next = (g.active_page == kNoPage)
                             ? 0u
                             : static_cast<u16>((g.active_page + 1u) % g.num_pages);
        // Recycling a page that still holds data is a drop-oldest event.
        BootDiagPageHeader existing{};
        if (read_page_header(next, &existing) && page_in_use(existing)) {
            g.wrap_count += 1u;
            wrapped = true;
        }
        if (inf_esc_core_boot_diag_flash_erase_page(next) != 1u) {
            return;
        }
        BootDiagPageHeader h{};
        h.magic = inf_esc_core::diag::kBootDiagPageMagic;
        h.page_seq = ++g.max_page_seq;
        h.boot_seq = g.boot_seq;
        h.reserved = 0u;
        if (inf_esc_core_boot_diag_flash_program(page_off(next), &h, sizeof(h)) != 1u) {
            return;
        }
        g.active_page = next;
        g.active_slot = 0u;
    }

    BootDiagRecord r{};
    r.boot_seq = g.boot_seq;
    r.code = code;
    r.severity = severity;
    r.flags = wrapped ? static_cast<u8>(inf_esc_core::diag::kBootDiagFlagWrapped) : 0u;
    r.context = context;

    const u32 off = page_off(g.active_page) + kHeaderBytes
                    + static_cast<u32>(g.active_slot) * kRecordBytes;
    if (inf_esc_core_boot_diag_flash_program(off, &r, sizeof(r)) != 1u) {
        return;
    }
    g.active_slot = static_cast<u16>(g.active_slot + 1u);
}

u16 inf_esc_core_boot_diag_count() noexcept {
    if (!g.begun) {
        inf_esc_core_boot_diag_begin();
    }
    if (!geometry_ready()) {
        return 0u;
    }
    u16 order[kMaxPages];
    const u16 pages = ordered_pages(order);
    u16 total = 0u;
    for (u16 i = 0u; i < pages; ++i) {
        total = static_cast<u16>(total + page_valid_count(order[i]));
    }
    return total;
}

u8 inf_esc_core_boot_diag_read(u16 index, BootDiagRecord* out) noexcept {
    if (out == nullptr) {
        return 0u;
    }
    if (!g.begun) {
        inf_esc_core_boot_diag_begin();
    }
    if (!geometry_ready()) {
        return 0u;
    }
    u16 order[kMaxPages];
    const u16 pages = ordered_pages(order);
    u16 seen = 0u;
    for (u16 i = 0u; i < pages; ++i) {
        const u16 cnt = page_valid_count(order[i]);
        if (index < static_cast<u16>(seen + cnt)) {
            BootDiagRecord r{};
            if (!read_record(order[i], static_cast<u16>(index - seen), &r)) {
                return 0u;
            }
            // Records from an earlier power cycle read back as replayed.
            if (r.boot_seq < g.boot_seq) {
                r.flags = static_cast<u8>(r.flags | inf_esc_core::diag::kBootDiagFlagReplayed);
            }
            *out = r;
            return 1u;
        }
        seen = static_cast<u16>(seen + cnt);
    }
    return 0u;
}

u32 inf_esc_core_boot_diag_wrap_count() noexcept {
    if (!g.begun) {
        inf_esc_core_boot_diag_begin();
    }
    return g.wrap_count;
}

void inf_esc_core_boot_diag_clear() noexcept {
    if (!g.begun) {
        inf_esc_core_boot_diag_begin();
    }
    if (geometry_ready()) {
        for (u16 p = 0u; p < g.num_pages; ++p) {
            (void)inf_esc_core_boot_diag_flash_erase_page(p);
        }
    }
    const u32 saved_boot_seq = g.boot_seq;
    std::memset(&g, 0, sizeof(g));
    g.begun = true;
    g.boot_seq = saved_boot_seq;
    g.active_page = kNoPage;
    load_geometry();
}

// Test introspection — host only. Resets the RAM state WITHOUT touching flash
// so a test can simulate a power cycle (records persist -> reset -> begin).
void inf_esc_core_boot_diag_test_reset_ram() noexcept {
    std::memset(&g, 0, sizeof(g));
}

} // extern "C"
