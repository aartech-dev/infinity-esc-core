/*
 * @file test_param_store.cpp
 *
 * Unit test for the persistent parameter store, over a simulated flash
 * that behaves like the real thing: erase sets bits, programming may
 * only clear them.
 *
 * The behaviours under test are the ones that decide whether a tuned
 * board comes back the same after a power cycle: last write wins,
 * compaction keeps exactly the surviving values, a torn write truncates
 * the scan instead of corrupting it, and a value the current build no
 * longer permits is refused on load rather than restored.
 */

#include <cassert>
#include <cstring>
#include <inf_esc_core/param/api_param_channel.hpp>
#include <inf_esc_core/param/api_param_store.hpp>

namespace param_api = inf_esc_core::param::api;

using inf_esc_core::base::u16;
using inf_esc_core::base::u32;
using inf_esc_core::base::u8;

namespace {

// Two pages of 128 bytes: (128-16)/8 = 14 entries each. Small on
// purpose so compaction is reachable in a test.
constexpr u32 kPageBytes = 128u;
constexpr u32 kPages = 2u;
constexpr u32 kRegionBytes = kPageBytes * kPages;
constexpr u32 kEntriesPerPage = (kPageBytes - 16u) / 8u;

u8 g_flash[kRegionBytes];
u32 g_erase_count = 0u;

constexpr u16 kIdA = 0x0101u;
constexpr u16 kIdB = 0x0102u;
constexpr u16 kIdNarrow = 0x0103u; // range [0..100] — used for the refusal case

u32 g_values[3] = {0u, 0u, 0u};

const param_api::ParamDescriptor kTable[] = {
    {kIdA, param_api::kParamFlagRuntimeWritable | param_api::kParamFlagPersisted, 1u, 0u, 65535u,
     1u, 1u, 4u, 0u},
    {kIdB, param_api::kParamFlagRuntimeWritable | param_api::kParamFlagPersisted, 1u, 0u, 65535u,
     1u, 1u, 4u, 0u},
    {kIdNarrow, param_api::kParamFlagRuntimeWritable | param_api::kParamFlagPersisted, 1u, 0u, 100u,
     1u, 1u, 4u, 0u},
};

int slot_of(u16 id) {
    if (id == kIdA) return 0;
    if (id == kIdB) return 1;
    if (id == kIdNarrow) return 2;
    return -1;
}

void wipe_flash() {
    std::memset(g_flash, 0xFF, sizeof(g_flash));
    g_erase_count = 0u;
}

} // namespace

extern "C" {

u32 inf_esc_core_param_store_flash_region_bytes() noexcept { return kRegionBytes; }
u32 inf_esc_core_param_store_flash_page_bytes() noexcept { return kPageBytes; }

u8 inf_esc_core_param_store_flash_read(u32 offset, void* out, u32 bytes) noexcept {
    if (offset + bytes > kRegionBytes) return 0u;
    std::memcpy(out, g_flash + offset, bytes);
    return 1u;
}

u8 inf_esc_core_param_store_flash_program(u32 offset, const void* data, u32 bytes) noexcept {
    if (offset + bytes > kRegionBytes) return 0u;
    const u8* src = static_cast<const u8*>(data);
    // Real flash can only clear bits without an erase.
    for (u32 i = 0u; i < bytes; ++i) {
        g_flash[offset + i] &= src[i];
    }
    return 1u;
}

u8 inf_esc_core_param_store_flash_erase_page(u32 page) noexcept {
    if (page >= kPages) return 0u;
    ++g_erase_count;
    std::memset(g_flash + (page * kPageBytes), 0xFF, kPageBytes);
    return 1u;
}

u16 inf_esc_core_param_provider_count() noexcept {
    return static_cast<u16>(sizeof(kTable) / sizeof(kTable[0]));
}
const param_api::ParamDescriptor* inf_esc_core_param_provider_table() noexcept { return kTable; }
u32 inf_esc_core_param_provider_mutable_mask() noexcept { return 0xFFFFFFFFu; }

u8 inf_esc_core_param_provider_read(u16 id, u32* out_value) noexcept {
    const int s = slot_of(id);
    if (s < 0 || out_value == nullptr) return 0u;
    *out_value = g_values[s];
    return 1u;
}

u8 inf_esc_core_param_provider_write(u16 id, u32 value) noexcept {
    const int s = slot_of(id);
    if (s < 0) return 0u;
    g_values[s] = value;
    return 1u;
}

u8 inf_esc_core_param_provider_commit(u8) noexcept { return 1u; }

} // extern "C"

int main() {
    wipe_flash();
    assert(inf_esc_core_param_store_available() == 1u);

    // --- a blank region is empty, not broken -----------------------------
    u16 applied = 0xFFFFu;
    u16 refused = 0xFFFFu;
    assert(inf_esc_core_param_store_load(&applied, &refused) == 1u);
    assert(applied == 0u && refused == 0u);

    // --- round trip -------------------------------------------------------
    assert(inf_esc_core_param_store_save_one(kIdA, 111u) == 1u);
    assert(inf_esc_core_param_store_save_one(kIdB, 222u) == 1u);

    g_values[0] = 0u;
    g_values[1] = 0u;
    assert(inf_esc_core_param_store_load(&applied, &refused) == 1u);
    assert(applied == 2u && refused == 0u);
    assert(g_values[0] == 111u);
    assert(g_values[1] == 222u);

    // --- last write wins --------------------------------------------------
    assert(inf_esc_core_param_store_save_one(kIdA, 333u) == 1u);
    g_values[0] = 0u;
    assert(inf_esc_core_param_store_load(&applied, &refused) == 1u);
    assert(g_values[0] == 333u);
    assert(applied == 2u); // A and B, not three entries

    // --- a value this build no longer permits is refused, not restored ----
    // Written while it was in range, then read back under a narrower rule.
    assert(inf_esc_core_param_store_save_one(kIdNarrow, 5000u) == 1u);
    g_values[2] = 42u;
    assert(inf_esc_core_param_store_load(&applied, &refused) == 1u);
    assert(refused == 1u);
    assert(g_values[2] == 42u); // untouched

    // --- boot-time reclaim keeps the survivors ----------------------------
    // Saves stop once the page is full; reclaiming is boot's job, and it
    // must carry the newest value of every id across.
    wipe_flash();
    g_values[0] = 0u;
    g_values[1] = 0u;
    assert(inf_esc_core_param_store_save_one(kIdB, 777u) == 1u);
    u32 last_a = 0u;
    for (u32 i = 0u; i < (kEntriesPerPage + 4u); ++i) {
        if (inf_esc_core_param_store_save_one(kIdA, 1000u + i) == 1u) {
            last_a = 1000u + i;
        }
    }
    assert(inf_esc_core_param_store_prepare() == 1u);

    g_values[0] = 0u;
    g_values[1] = 0u;
    assert(inf_esc_core_param_store_load(&applied, &refused) == 1u);
    assert(g_values[0] == last_a); // newest A survived the reclaim
    assert(g_values[1] == 777u);   // and B was not lost with the old copies

    // --- a torn write truncates the scan rather than corrupting it --------
    // Corrupt one entry mid-page; everything after it must be ignored.
    wipe_flash();
    g_values[0] = 0u;
    g_values[1] = 0u;
    assert(inf_esc_core_param_store_save_one(kIdA, 11u) == 1u);
    assert(inf_esc_core_param_store_save_one(kIdB, 22u) == 1u);
    g_flash[16 + 8 + 6] = 0x00u; // clobber the second entry's check word
    g_flash[16 + 8 + 7] = 0x00u;
    assert(inf_esc_core_param_store_load(&applied, &refused) == 1u);
    assert(applied == 1u);
    assert(g_values[0] == 11u);
    assert(g_values[1] == 0u); // never reached

    // --- housekeeping happens ahead of time, not on the next save --------
    //
    // The erase is the expensive operation. It must not land on whichever
    // save happens to find the page full; it belongs to the moment the
    // caller is already stopped and powered. These checks pin that down.
    wipe_flash();
    assert(inf_esc_core_param_store_prepare() == 1u);
    {
        // A fresh, prepared store takes an entry with no erase at all.
        const u32 erases_before = g_erase_count;
        assert(inf_esc_core_param_store_save_one(kIdA, 1u) == 1u);
        assert(g_erase_count == erases_before);
    }

    {
        // Fill the page. A save that runs out of room is refused rather
        // than erasing to make space: erasing is when the stored values
        // are most exposed, and on a track power cuts are routine.
        const u32 erases_before = g_erase_count;
        u32 accepted = 0u;
        for (u32 i = 0u; i < (kEntriesPerPage * 2u); ++i) {
            if (inf_esc_core_param_store_save_one(kIdA, 2000u + i) == 1u) {
                ++accepted;
            }
        }
        assert(accepted < (kEntriesPerPage * 2u)); // it did fill up
        assert(g_erase_count == erases_before);    // and never erased

        // Reclaiming is boot's job. After it, saves work again, the
        // surviving value is the newest one, and nothing was lost.
        assert(inf_esc_core_param_store_prepare() == 1u);
        assert(inf_esc_core_param_store_save_one(kIdB, 4242u) == 1u);

        g_values[0] = 0u;
        g_values[1] = 0u;
        assert(inf_esc_core_param_store_load(&applied, &refused) == 1u);
        assert(g_values[0] == 2000u + accepted - 1u);
        assert(g_values[1] == 4242u);
    }

    // --- clearing voids without erasing ----------------------------------
    {
        wipe_flash();
        assert(inf_esc_core_param_store_save_one(kIdA, 555u) == 1u);
        assert(inf_esc_core_param_store_save_one(kIdB, 666u) == 1u);

        const u32 erases_before = g_erase_count;
        assert(inf_esc_core_param_store_clear() == 1u);
        assert(g_erase_count == erases_before); // a marker, not an erase

        g_values[0] = 0u;
        g_values[1] = 0u;
        assert(inf_esc_core_param_store_load(&applied, &refused) == 1u);
        assert(applied == 0u); // everything before the marker is void
        assert(g_values[0] == 0u);
        assert(g_values[1] == 0u);

        // ...and saving after a clear still works, on top of the marker.
        assert(inf_esc_core_param_store_save_one(kIdA, 777u) == 1u);
        g_values[0] = 0u;
        assert(inf_esc_core_param_store_load(&applied, &refused) == 1u);
        assert(applied == 1u);
        assert(g_values[0] == 777u);
    }

    return 0;
}
