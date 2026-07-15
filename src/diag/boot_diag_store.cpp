/*
 * @file boot_diag_store.cpp
 * @brief RAM-staged, flash-backed BOOT diagnostic store (drop-oldest ring).
 *
 * Holds the most recent INF_ESC_BOOT_DIAG_CAPACITY boot records in a RAM ring
 * and mirrors them to a board-owned flash region through weak hooks. The store
 * is written by the boot unit (reset / bootstrap / bootloader) and read back
 * by the bootloader transport with no firmware present.
 *
 * Overflow is drop-oldest: a full ring overwrites its oldest slot and the new
 * record carries kBootDiagFlagWrapped. Flash flush lays records out oldest-
 * first behind a 16-byte header so the read-back order is stable.
 *
 * [placeholder-version: boot_diag_store.cpp v1]
 */

#include <inf_esc_core/diag/api_boot_diag_store.hpp>

#include <cstring>

namespace {

using inf_esc_core::base::u8;
using inf_esc_core::base::u16;
using inf_esc_core::base::u32;
using inf_esc_core::diag::BootDiagRecord;
using inf_esc_core::diag::BootDiagStoreHeader;

constexpr u16 kCap = inf_esc_core::diag::kBootDiagCapacity;

struct RingState {
    BootDiagRecord slots[kCap];
    u16 head;        ///< index of the oldest held record
    u16 count;       ///< number of valid records (<= kCap)
    u32 wrap_count;  ///< drop-oldest events
    u32 boot_seq;    ///< current power-on sequence
    bool begun;
};

RingState g{};

inline u16 ring_index(u16 logical) noexcept {
    return static_cast<u16>((g.head + logical) % kCap);
}

} // namespace

extern "C" {

// --- Weak board flash hooks: RAM-only by default. --------------------------

[[gnu::weak]] u32 inf_esc_core_boot_diag_flash_region_bytes() noexcept { return 0u; }
[[gnu::weak]] u8  inf_esc_core_boot_diag_flash_read(u32, void*, u32) noexcept { return 0u; }
[[gnu::weak]] u8  inf_esc_core_boot_diag_flash_write(u32, const void*, u32) noexcept { return 0u; }
[[gnu::weak]] u8  inf_esc_core_boot_diag_flash_erase() noexcept { return 0u; }

void inf_esc_core_boot_diag_rev_1() noexcept {}

void inf_esc_core_boot_diag_begin() noexcept {
    if (g.begun) {
        return;
    }
    g.head = 0u;
    g.count = 0u;
    g.wrap_count = 0u;
    g.boot_seq = 1u;

    const u32 region = inf_esc_core_boot_diag_flash_region_bytes();
    const u32 need = static_cast<u32>(sizeof(BootDiagStoreHeader))
                   + static_cast<u32>(kCap) * static_cast<u32>(sizeof(BootDiagRecord));

    BootDiagStoreHeader hdr{};
    if (region >= need
        && inf_esc_core_boot_diag_flash_read(0u, &hdr, sizeof(hdr)) == 1u
        && hdr.magic == inf_esc_core::diag::kBootDiagStoreMagic
        && hdr.layout_rev == inf_esc_core::diag::kBootDiagLayoutRev) {

        u16 n = hdr.record_count;
        if (n > kCap) {
            n = kCap;
        }
        for (u16 i = 0; i < n; ++i) {
            BootDiagRecord r{};
            const u32 off = static_cast<u32>(sizeof(BootDiagStoreHeader))
                          + static_cast<u32>(i) * static_cast<u32>(sizeof(BootDiagRecord));
            if (inf_esc_core_boot_diag_flash_read(off, &r, sizeof(r)) != 1u) {
                break;
            }
            r.flags = static_cast<u8>(r.flags | inf_esc_core::diag::kBootDiagFlagReplayed);
            g.slots[i] = r;
            g.count = static_cast<u16>(g.count + 1u);
        }
        g.wrap_count = hdr.wrap_count;
        g.boot_seq = hdr.boot_seq + 1u;
    }

    g.begun = true;
}

void inf_esc_core_boot_diag_record(u16 code, u8 severity, u32 context) noexcept {
    if (!g.begun) {
        inf_esc_core_boot_diag_begin();
    }

    BootDiagRecord r{};
    r.boot_seq = g.boot_seq;
    r.code = code;
    r.severity = severity;
    r.flags = 0u;
    r.context = context;

    if (g.count < kCap) {
        const u16 slot = ring_index(g.count);
        g.slots[slot] = r;
        g.count = static_cast<u16>(g.count + 1u);
    } else {
        // Full: overwrite oldest, advance head, flag the wrap.
        r.flags = static_cast<u8>(r.flags | inf_esc_core::diag::kBootDiagFlagWrapped);
        g.slots[g.head] = r;
        g.head = static_cast<u16>((g.head + 1u) % kCap);
        g.wrap_count += 1u;
    }
}

u16 inf_esc_core_boot_diag_count() noexcept {
    return g.count;
}

u8 inf_esc_core_boot_diag_read(u16 index, BootDiagRecord* out) noexcept {
    if (out == nullptr || index >= g.count) {
        return 0u;
    }
    *out = g.slots[ring_index(index)];
    return 1u;
}

u32 inf_esc_core_boot_diag_wrap_count() noexcept {
    return g.wrap_count;
}

void inf_esc_core_boot_diag_flush() noexcept {
    const u32 region = inf_esc_core_boot_diag_flash_region_bytes();
    const u32 need = static_cast<u32>(sizeof(BootDiagStoreHeader))
                   + static_cast<u32>(kCap) * static_cast<u32>(sizeof(BootDiagRecord));
    if (region < need) {
        return; // RAM-only.
    }
    if (inf_esc_core_boot_diag_flash_erase() != 1u) {
        return;
    }

    BootDiagStoreHeader hdr{};
    hdr.magic = inf_esc_core::diag::kBootDiagStoreMagic;
    hdr.layout_rev = inf_esc_core::diag::kBootDiagLayoutRev;
    hdr.record_count = g.count;
    hdr.wrap_count = g.wrap_count;
    hdr.boot_seq = g.boot_seq;
    if (inf_esc_core_boot_diag_flash_write(0u, &hdr, sizeof(hdr)) != 1u) {
        return;
    }

    // Records laid out oldest-first so a plain sequential read-back is ordered.
    for (u16 i = 0; i < g.count; ++i) {
        const BootDiagRecord& r = g.slots[ring_index(i)];
        const u32 off = static_cast<u32>(sizeof(BootDiagStoreHeader))
                      + static_cast<u32>(i) * static_cast<u32>(sizeof(BootDiagRecord));
        if (inf_esc_core_boot_diag_flash_write(off, &r, sizeof(r)) != 1u) {
            return;
        }
    }
}

void inf_esc_core_boot_diag_clear() noexcept {
    g.head = 0u;
    g.count = 0u;
    g.wrap_count = 0u;
    std::memset(g.slots, 0, sizeof(g.slots));
    const u32 region = inf_esc_core_boot_diag_flash_region_bytes();
    if (region >= sizeof(BootDiagStoreHeader)) {
        (void)inf_esc_core_boot_diag_flash_erase();
    }
}

// Test introspection — host only. Resets the RAM ring WITHOUT touching flash
// so a test can simulate a power cycle (flush -> reset RAM -> begin reloads).
void inf_esc_core_boot_diag_test_reset_ram() noexcept {
    std::memset(&g, 0, sizeof(g));
}

} // extern "C"
