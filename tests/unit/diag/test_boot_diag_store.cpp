/*
 * @file test_boot_diag_store.cpp
 *
 * Verifies the persistent BOOT diagnostic store:
 *   - record / count / ordered read-back (oldest first).
 *   - drop-oldest overflow with the wrapped flag + wrap counter.
 *   - flash persistence round-trip across a simulated power cycle, with the
 *     replayed flag and a bumped boot sequence.
 *
 * Strong flash hooks back a fake byte region so the store persists in-test.
 * The store TU is compiled separately (linked) so these strong hooks override
 * its weak defaults.
 *
 * [placeholder-version: test_boot_diag_store.cpp v1]
 */

#include <inf_esc_core/diag/api_boot_diag_store.hpp>

#include <cstdio>
#include <cstring>

namespace diag = inf_esc_core::diag;
using inf_esc_core::base::u8;
using inf_esc_core::base::u16;
using inf_esc_core::base::u32;
using inf_esc_core::base::u64;

// --- Fake board flash region (strong overrides of the store's weak hooks). --
namespace {
constexpr u32 kRegionBytes =
    sizeof(diag::BootDiagStoreHeader)
    + static_cast<u32>(diag::kBootDiagCapacity) * sizeof(diag::BootDiagRecord);
u8 g_fake_flash[kRegionBytes];
}

extern "C" {
u32 inf_esc_core_boot_diag_flash_region_bytes() noexcept { return kRegionBytes; }
u8 inf_esc_core_boot_diag_flash_read(u32 off, void* dst, u32 len) noexcept {
    if (static_cast<u64>(off) + len > kRegionBytes) return 0u;
    std::memcpy(dst, g_fake_flash + off, len);
    return 1u;
}
u8 inf_esc_core_boot_diag_flash_write(u32 off, const void* src, u32 len) noexcept {
    if (static_cast<u64>(off) + len > kRegionBytes) return 0u;
    std::memcpy(g_fake_flash + off, src, len);
    return 1u;
}
u8 inf_esc_core_boot_diag_flash_erase() noexcept {
    std::memset(g_fake_flash, 0xFF, kRegionBytes);
    return 1u;
}
void inf_esc_core_boot_diag_test_reset_ram() noexcept;
}

int main() {
    std::memset(g_fake_flash, 0xFF, kRegionBytes);
    inf_esc_core_boot_diag_test_reset_ram();
    inf_esc_core_boot_diag_begin();

    // Record three ordered codes (args: code, severity, context).
    inf_esc_core_boot_diag_record(0x0301u, diag::kBootDiagFatal, 0x08001000u);
    inf_esc_core_boot_diag_record(0x0302u, diag::kBootDiagCritical, 0xABCDu);
    inf_esc_core_boot_diag_record(0x0201u, diag::kBootDiagWarning, 7u);

    if (inf_esc_core_boot_diag_count() != 3u) {
        std::fprintf(stderr, "[boot-store] count != 3 (got %u)\n",
                     inf_esc_core_boot_diag_count());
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

    // Drop-oldest: fill past capacity.
    inf_esc_core_boot_diag_clear();
    const u16 cap = diag::kBootDiagCapacity;
    for (u32 i = 0; i < static_cast<u32>(cap) + 5u; ++i) {
        inf_esc_core_boot_diag_record(
            static_cast<u16>(0x0400u + (i & 0xFu)), diag::kBootDiagInfo, i);
    }
    if (inf_esc_core_boot_diag_count() != cap) {
        std::fprintf(stderr, "[boot-store] count after overflow != capacity\n");
        return 5;
    }
    if (inf_esc_core_boot_diag_wrap_count() != 5u) {
        std::fprintf(stderr, "[boot-store] wrap_count != 5 (got %u)\n",
                     inf_esc_core_boot_diag_wrap_count());
        return 6;
    }
    // Oldest surviving record is the 6th one written (context == 5).
    if (inf_esc_core_boot_diag_read(0u, &r) != 1u || r.context != 5u) {
        std::fprintf(stderr, "[boot-store] oldest survivor context != 5 (got %u)\n",
                     r.context);
        return 7;
    }
    // Newest carries the wrapped flag.
    if (inf_esc_core_boot_diag_read(static_cast<u16>(cap - 1u), &r) != 1u
        || (r.flags & diag::kBootDiagFlagWrapped) == 0u) {
        std::fprintf(stderr, "[boot-store] newest record missing wrapped flag\n");
        return 8;
    }

    // Persistence round-trip across a simulated reboot.
    inf_esc_core_boot_diag_clear();
    inf_esc_core_boot_diag_record(0x0305u, diag::kBootDiagFatal, 0xDEADu);
    inf_esc_core_boot_diag_record(0x0102u, diag::kBootDiagCritical, 0x1234u);
    inf_esc_core_boot_diag_flush();
    const u32 seq_before = [&]{ diag::BootDiagRecord t{};
        inf_esc_core_boot_diag_read(0u, &t); return t.boot_seq; }();

    inf_esc_core_boot_diag_test_reset_ram();   // simulate power cycle (RAM lost)
    inf_esc_core_boot_diag_begin();            // reload from fake flash

    if (inf_esc_core_boot_diag_count() != 2u) {
        std::fprintf(stderr, "[boot-store] reload count != 2 (got %u)\n",
                     inf_esc_core_boot_diag_count());
        return 9;
    }
    if (inf_esc_core_boot_diag_read(0u, &r) != 1u || r.code != 0x0305u
        || r.context != 0xDEADu
        || (r.flags & diag::kBootDiagFlagReplayed) == 0u) {
        std::fprintf(stderr, "[boot-store] replayed record mismatch/flag missing\n");
        return 10;
    }
    // Replayed records keep their write-time boot_seq...
    if (r.boot_seq != seq_before) {
        std::fprintf(stderr, "[boot-store] replayed boot_seq changed (%u -> %u)\n",
                     seq_before, r.boot_seq);
        return 11;
    }
    // ...while a record written after the reboot carries the bumped sequence.
    inf_esc_core_boot_diag_record(0x0303u, diag::kBootDiagWarning, 0u);
    if (inf_esc_core_boot_diag_read(2u, &r) != 1u || r.boot_seq != seq_before + 1u) {
        std::fprintf(stderr, "[boot-store] new record boot_seq not bumped (%u -> %u)\n",
                     seq_before, r.boot_seq);
        return 12;
    }

    std::fprintf(stderr, "[boot-store] OK (order + drop-oldest + persist reload)\n");
    return 0;
}
