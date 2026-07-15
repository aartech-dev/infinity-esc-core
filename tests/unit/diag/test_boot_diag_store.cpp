/*
 * @file test_boot_diag_store.cpp
 *
 * Verifies the flash-direct page-ring BOOT diagnostic store:
 *   - record / count / ordered read-back (oldest-first) served from flash.
 *   - page-granular drop-oldest with the wrapped flag + wrap counter.
 *   - persistence across a simulated power cycle: records survive a RAM reset,
 *     re-scan on begin, read back with the replayed flag, and new records carry
 *     the bumped boot sequence.
 *
 * A fake byte region models the board flash with real clear-bits program
 * semantics and page erase. Small pages keep the ring math easy to reason
 * about; the store reads its geometry from the hooks.
 *
 * [placeholder-version: test_boot_diag_store.cpp v2]
 */

#include <inf_esc_core/diag/api_boot_diag_store.hpp>

#include <cstdio>
#include <cstring>

namespace diag = inf_esc_core::diag;
using inf_esc_core::base::u8;
using inf_esc_core::base::u16;
using inf_esc_core::base::u32;

namespace {
constexpr u32 kPageBytes = 128u;                 // (128-16)/12 = 9 records/page
constexpr u32 kPages = 4u;                        // capacity 36
constexpr u32 kRegionBytes = kPageBytes * kPages;
u8 g_flash[kRegionBytes];
}

extern "C" {
u32 inf_esc_core_boot_diag_flash_region_bytes() noexcept { return kRegionBytes; }
u32 inf_esc_core_boot_diag_flash_page_bytes() noexcept { return kPageBytes; }
u8 inf_esc_core_boot_diag_flash_read(u32 off, void* dst, u32 len) noexcept {
    if (static_cast<unsigned long>(off) + len > kRegionBytes) return 0u;
    std::memcpy(dst, g_flash + off, len);
    return 1u;
}
u8 inf_esc_core_boot_diag_flash_program(u32 off, const void* src, u32 len) noexcept {
    if (static_cast<unsigned long>(off) + len > kRegionBytes) return 0u;
    const u8* s = static_cast<const u8*>(src);
    for (u32 i = 0; i < len; ++i) {
        g_flash[off + i] = static_cast<u8>(g_flash[off + i] & s[i]); // clear-bits
    }
    return 1u;
}
u8 inf_esc_core_boot_diag_flash_erase_page(u32 page) noexcept {
    if (page >= kPages) return 0u;
    std::memset(g_flash + page * kPageBytes, 0xFF, kPageBytes);
    return 1u;
}
void inf_esc_core_boot_diag_test_reset_ram() noexcept;
}

static void erase_all() {
    std::memset(g_flash, 0xFF, kRegionBytes);
}

int main() {
    erase_all();
    inf_esc_core_boot_diag_test_reset_ram();
    inf_esc_core_boot_diag_begin();

    // Ordered read-back of three records.
    inf_esc_core_boot_diag_record(0x0301u, diag::kBootDiagFatal, 0x08001000u);
    inf_esc_core_boot_diag_record(0x0302u, diag::kBootDiagCritical, 0xABCDu);
    inf_esc_core_boot_diag_record(0x0201u, diag::kBootDiagWarning, 7u);
    if (inf_esc_core_boot_diag_count() != 3u) {
        std::fprintf(stderr, "[boot-store] count != 3 (got %u)\n", inf_esc_core_boot_diag_count());
        return 1;
    }
    diag::BootDiagRecord r{};
    if (inf_esc_core_boot_diag_read(0u, &r) != 1u || r.code != 0x0301u
        || r.severity != diag::kBootDiagFatal || r.context != 0x08001000u) {
        std::fprintf(stderr, "[boot-store] oldest record mismatch\n");
        return 2;
    }
    if (inf_esc_core_boot_diag_read(2u, &r) != 1u || r.code != 0x0201u) {
        std::fprintf(stderr, "[boot-store] newest record mismatch\n");
        return 3;
    }
    if (inf_esc_core_boot_diag_read(3u, &r) != 0u) {
        std::fprintf(stderr, "[boot-store] out-of-range read did not fail\n");
        return 4;
    }

    // Drop-oldest: 40 records into a 36-capacity ring (9 per page x 4 pages).
    erase_all();
    inf_esc_core_boot_diag_test_reset_ram();
    inf_esc_core_boot_diag_begin();
    for (u32 i = 0; i < 40u; ++i) {
        inf_esc_core_boot_diag_record(static_cast<u16>(0x0301u + i),
                                      diag::kBootDiagInfo, i);
    }
    // pages by seq: page1(9-17), page2(18-26), page3(27-35), page0-recycled(36-39)
    if (inf_esc_core_boot_diag_count() != 31u) {
        std::fprintf(stderr, "[boot-store] post-wrap count != 31 (got %u)\n",
                     inf_esc_core_boot_diag_count());
        return 5;
    }
    if (inf_esc_core_boot_diag_wrap_count() != 1u) {
        std::fprintf(stderr, "[boot-store] wrap_count != 1 (got %u)\n",
                     inf_esc_core_boot_diag_wrap_count());
        return 6;
    }
    if (inf_esc_core_boot_diag_read(0u, &r) != 1u || r.context != 9u) {
        std::fprintf(stderr, "[boot-store] oldest survivor context != 9 (got %u)\n", r.context);
        return 7;
    }
    if (inf_esc_core_boot_diag_read(30u, &r) != 1u || r.context != 39u) {
        std::fprintf(stderr, "[boot-store] newest context != 39 (got %u)\n", r.context);
        return 8;
    }
    // First record of the recycled page (context 36) carries the wrapped flag;
    // it sits at logical index 27 (after page1+page2+page3 = 27 records).
    if (inf_esc_core_boot_diag_read(27u, &r) != 1u || r.context != 36u
        || (r.flags & diag::kBootDiagFlagWrapped) == 0u) {
        std::fprintf(stderr, "[boot-store] recycled-page first record missing wrapped flag (ctx=%u flags=0x%02X)\n",
                     r.context, r.flags);
        return 9;
    }

    // Persistence across a simulated reboot.
    erase_all();
    inf_esc_core_boot_diag_test_reset_ram();
    inf_esc_core_boot_diag_begin();
    inf_esc_core_boot_diag_record(0x0305u, diag::kBootDiagFatal, 0xDEADu);
    inf_esc_core_boot_diag_record(0x0102u, diag::kBootDiagCritical, 0x1234u);
    u32 seq_before = 0u;
    if (inf_esc_core_boot_diag_read(0u, &r) == 1u) seq_before = r.boot_seq;

    inf_esc_core_boot_diag_test_reset_ram(); // power cycle: RAM lost, flash kept
    inf_esc_core_boot_diag_begin();          // rescan flash

    if (inf_esc_core_boot_diag_count() != 2u) {
        std::fprintf(stderr, "[boot-store] reload count != 2 (got %u)\n",
                     inf_esc_core_boot_diag_count());
        return 10;
    }
    if (inf_esc_core_boot_diag_read(0u, &r) != 1u || r.code != 0x0305u
        || r.context != 0xDEADu
        || (r.flags & diag::kBootDiagFlagReplayed) == 0u) {
        std::fprintf(stderr, "[boot-store] replayed record mismatch/flag missing\n");
        return 11;
    }
    if (r.boot_seq != seq_before) {
        std::fprintf(stderr, "[boot-store] replayed boot_seq changed (%u -> %u)\n",
                     seq_before, r.boot_seq);
        return 12;
    }
    // A record written after the reboot carries the bumped sequence.
    inf_esc_core_boot_diag_record(0x0303u, diag::kBootDiagWarning, 0u);
    if (inf_esc_core_boot_diag_read(2u, &r) != 1u || r.boot_seq != seq_before + 1u) {
        std::fprintf(stderr, "[boot-store] new record boot_seq not bumped (%u -> %u)\n",
                     seq_before, r.boot_seq);
        return 13;
    }

    std::fprintf(stderr, "[boot-store] OK (flash page-ring: order + drop-oldest + persist)\n");
    return 0;
}
