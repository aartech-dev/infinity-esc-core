/*
 * @file test_bootloader_native_handler.cpp
 * @brief Host test — Core-native single-slot OTA handler.
 *
 * Drives inf_esc_core_bootloader_handle_native_packet end to end against a
 * RAM flash backend + stub board ABI (get_state / get_flash_layout /
 * export_header_family). Covers the packet codec, the nine-command
 * dispatch and the erase -> write -> verify(CRC) -> jump happy path plus
 * the write-before-erase, bad-checksum and wrong-CRC error paths. The
 * native handler TU is compiled directly into this test (see the board
 * ABI stubs below overriding the handler's weak hooks); inf_esc_core is
 * NOT linked so bootloader_stub's ABI symbols do not collide.
 *
 * [placeholder-version: test_bootloader_native_handler.cpp v1]
 */

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include <inf_esc_core/bootloader/api/api_bootloader.hpp>

namespace api = inf_esc_core::bootloader::api;

namespace {
constexpr std::uint32_t kAppBase = 0x08002000u;
constexpr std::uint32_t kAppBytes = 0x1000u;
std::uint8_t g_flash[kAppBytes];

std::uint8_t sum8(const std::uint8_t* p, std::uint32_t n) {
    std::uint32_t s = 0u;
    for (std::uint32_t i = 0u; i < n; ++i) s += p[i];
    return static_cast<std::uint8_t>(s & 0xFFu);
}

std::uint32_t crc32_ref(const std::uint8_t* d, std::uint32_t n) {
    std::uint32_t c = 0xFFFFFFFFu;
    for (std::uint32_t i = 0u; i < n; ++i) {
        c ^= d[i];
        for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88420u & (0u - (c & 1u)));
    }
    return ~c;
}
}  // namespace

// --- Board ABI the handler depends on (would come from the board TU) ---
extern "C" void inf_esc_core_bootloader_get_state(api::BootloaderState* o) noexcept {
    *o = api::BootloaderState{};
    o->magic = 0x42535431u;
    o->active_slot = 0u;
    o->health_a = 1u;
    o->pending = 0u;
    o->run_count_a = 7u;
}
extern "C" void inf_esc_core_bootloader_get_flash_layout(api::BootloaderFlashLayout* o) noexcept {
    *o = api::BootloaderFlashLayout{};
    o->flash_base = 0x08000000u;
    o->flash_bytes = 0x10000u;
    o->page_bytes = 2048u;
    o->appa_base = kAppBase;
    o->appa_bytes = kAppBytes;
    o->cfg_bytes = 0u;
}
extern "C" std::uint32_t inf_esc_core_bootloader_export_header_family(
    std::uint8_t* o, std::uint32_t c) noexcept {
    const std::uint8_t hdr[8] = {'H', 'D', 'R', '!', 1, 2, 3, 4};
    if (c < sizeof(hdr)) return sizeof(hdr);
    std::memcpy(o, hdr, sizeof(hdr));
    return sizeof(hdr);
}
// Override the handler's weak flash hooks with a RAM backend.
extern "C" int inf_esc_core_bootloader_flash_erase(std::uint32_t a, std::uint32_t b) noexcept {
    if (a < kAppBase || (a - kAppBase) + b > kAppBytes) return 1;
    std::memset(g_flash + (a - kAppBase), 0xFF, b);
    return 0;
}
extern "C" int inf_esc_core_bootloader_flash_write(std::uint32_t a, const std::uint8_t* d,
                                                   std::uint32_t b) noexcept {
    if (a < kAppBase || (a - kAppBase) + b > kAppBytes) return 1;
    std::memcpy(g_flash + (a - kAppBase), d, b);
    return 0;
}
extern "C" std::uint8_t inf_esc_core_bootloader_flash_read_byte(std::uint32_t a) noexcept {
    return (a < kAppBase || (a - kAppBase) >= kAppBytes) ? 0xFFu : g_flash[a - kAppBase];
}

extern "C" std::uint32_t inf_esc_core_bootloader_handle_native_packet(
    const std::uint8_t*, std::uint32_t, std::uint8_t*, std::uint32_t) noexcept;

namespace {
struct Resp {
    bool ok;
    std::uint8_t cmd;
    std::uint8_t payload[1024];
    std::uint32_t len;
};

Resp call(std::uint8_t cmd, const std::uint8_t* pl, std::uint32_t pl_len) {
    std::uint8_t frame[1200];
    frame[0] = 'I';
    frame[1] = 'N';
    frame[2] = cmd;
    frame[3] = static_cast<std::uint8_t>(pl_len & 0xFFu);
    frame[4] = static_cast<std::uint8_t>((pl_len >> 8) & 0xFFu);
    if (pl_len) std::memcpy(frame + 5, pl, pl_len);
    frame[5 + pl_len] = sum8(frame + 2, 3 + pl_len);
    std::uint8_t out[1200];
    std::uint32_t n = inf_esc_core_bootloader_handle_native_packet(frame, 6 + pl_len, out,
                                                                   sizeof(out));
    Resp r{};
    if (n == 0u) return r;
    r.ok = true;
    r.cmd = out[2];
    r.len = static_cast<std::uint32_t>(out[3]) | (static_cast<std::uint32_t>(out[4]) << 8);
    std::memcpy(r.payload, out + 5, r.len);
    return r;
}

bool payload_is(const Resp& r, const char* s) {
    const std::uint32_t n = static_cast<std::uint32_t>(std::strlen(s));
    return r.len == n && std::memcmp(r.payload, s, n) == 0;
}
}  // namespace

int main() {
    auto id = call(0x01, nullptr, 0);
    assert(id.ok && id.len == 32u);
    auto cap = call(0x02, nullptr, 0);
    assert(cap.ok && cap.len == 24u);
    const std::uint32_t cmd_mask = static_cast<std::uint32_t>(cap.payload[4]) |
                                   (static_cast<std::uint32_t>(cap.payload[5]) << 8) |
                                   (static_cast<std::uint32_t>(cap.payload[6]) << 16) |
                                   (static_cast<std::uint32_t>(cap.payload[7]) << 24);
    assert(cmd_mask == 0x1FFu);
    auto hdr = call(0x05, nullptr, 0);
    assert(hdr.ok && hdr.len == 8u && hdr.payload[0] == 'H');

    // write before erase -> not_erased
    const std::uint8_t w0[5] = {0, 0, 0, 0, 0xDE};
    assert(payload_is(call(0x07, w0, 5), "error=not_erased"));

    assert(payload_is(call(0x06, nullptr, 0), "ok"));  // erase
    const std::uint8_t img[4] = {0xDE, 0xAD, 0xBE, 0xEF};
    const std::uint8_t w[8] = {0, 0, 0, 0, img[0], img[1], img[2], img[3]};
    assert(payload_is(call(0x07, w, 8), "ok"));  // write @offset 0
    assert(g_flash[0] == 0xDE && g_flash[3] == 0xEF);

    const std::uint32_t c = crc32_ref(img, 4);
    const std::uint8_t vp[8] = {4, 0, 0, 0, static_cast<std::uint8_t>(c),
                                static_cast<std::uint8_t>(c >> 8),
                                static_cast<std::uint8_t>(c >> 16),
                                static_cast<std::uint8_t>(c >> 24)};
    assert(payload_is(call(0x08, vp, 8), "ok"));   // verify
    assert(payload_is(call(0x09, nullptr, 0), "ok"));  // jump (status was verified)

    // bad checksum frame -> handler returns 0
    std::uint8_t bad[6] = {'I', 'N', 0x01, 0, 0, 0xFF};
    std::uint8_t o[64];
    assert(inf_esc_core_bootloader_handle_native_packet(bad, 6, o, sizeof(o)) == 0u);

    // verify with wrong crc -> error
    const std::uint8_t vb[8] = {4, 0, 0, 0, 1, 2, 3, 4};
    assert(payload_is(call(0x08, vb, 8), "error=verify_crc"));

    std::puts("[bootloader-native-handler] OK");
    return 0;
}
