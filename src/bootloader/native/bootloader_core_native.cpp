/*
 * @file bootloader_core_native.cpp
 * @brief Core-native bootloader OTA handler (single-slot, lean).
 *
 * Core's own native-protocol update handler for the Core/Standard lane.
 * Independent of the Engine's single_slot handler (Core and Engine boots
 * are separate implementations); it only shares the wire-ABI headers.
 * Deliberately lighter than the Engine variant: nine commands, single
 * slot, no diagnostic/flash-log readback, no dual-slot rotation, no
 * persistent-state mirror, no competition lock.
 *
 * The wire format matches the shared native protocol so the same host
 * tool (inf-esc-cli / tools.adapters.native) drives both boots:
 *   frame = 'I','N', command, len_lo, len_hi, payload[len], checksum
 *   checksum = (sum of bytes[2 .. end-1]) & 0xFF
 *
 * The handler owns only OTA-session state. Persistent board state and the
 * flash layout come through the Core bootloader ABI the board already
 * implements (inf_esc_core_bootloader_get_state / _get_flash_layout /
 * _export_header_family). Flash IO, transport and per-unit identity are
 * board-provided weak-symbol overrides; a CRC32 software default is
 * supplied so verify works with no board CRC peripheral.
 *
 * [placeholder-version: bootloader_core_native.cpp v1]
 */

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include <inf_esc_core/bootloader/api/api_bootloader.hpp>
#include <inf_esc_core/bootloader/api/api_bootloader_headers.hpp>

#ifndef INF_ESC_CORE_BOOT_MAX_TRANSFER_BYTES
#define INF_ESC_CORE_BOOT_MAX_TRANSFER_BYTES 512u
#endif
#ifndef INF_ESC_CORE_BOOT_TIMEOUT_MS
#define INF_ESC_CORE_BOOT_TIMEOUT_MS 1000u
#endif
#ifndef INF_ESC_CORE_BOOT_PROTOCOL_REVISION
#define INF_ESC_CORE_BOOT_PROTOCOL_REVISION 1u
#endif
// Which transports the Core boot advertises. Default UART (bit 0) — the
// host-link the WiFi-link dongle bridges. A board can override.
#ifndef INF_ESC_CORE_BOOT_TRANSPORT_MASK
#define INF_ESC_CORE_BOOT_TRANSPORT_MASK 1u
#endif
#ifndef INF_ESC_CORE_BOOT_BOARD_UUID_HEX
#define INF_ESC_CORE_BOOT_BOARD_UUID_HEX 00000000000000000000000000000000
#endif

#define INF_ESC_CORE_BOOT_STR_IMPL(x) #x
#define INF_ESC_CORE_BOOT_STR(x) INF_ESC_CORE_BOOT_STR_IMPL(x)

namespace boot_api = inf_esc_core::bootloader::api;
namespace header_api = inf_esc_core::bootloader::api;

// ---------------------------------------------------------------------------
// Board extension surface. Weak defaults keep host/stub builds linking; a
// board overrides flash IO, transport and identity with concrete code. The
// CRC32 default is a functional software implementation (a board may replace
// it with a hardware-CRC peripheral).
// ---------------------------------------------------------------------------
extern "C" {

__attribute__((weak)) const char*
inf_esc_core_bootloader_runtime_board_uuid_hex() noexcept {
    return nullptr;
}

__attribute__((weak)) int
inf_esc_core_bootloader_transport_try_read_byte(std::uint8_t* out) noexcept {
    (void)out;
    return 0;
}

__attribute__((weak)) int
inf_esc_core_bootloader_transport_write_bytes(const std::uint8_t* data,
                                              std::uint32_t bytes) noexcept {
    (void)data;
    (void)bytes;
    return 0;
}

__attribute__((weak)) void inf_esc_core_bootloader_transport_idle() noexcept {}

__attribute__((weak)) void
inf_esc_core_bootloader_transport_on_jump_requested() noexcept {}

__attribute__((weak)) int
inf_esc_core_bootloader_flash_erase(std::uint32_t addr,
                                    std::uint32_t bytes) noexcept {
    (void)addr;
    (void)bytes;
    return 0;
}

__attribute__((weak)) int
inf_esc_core_bootloader_flash_write(std::uint32_t addr,
                                    const std::uint8_t* data,
                                    std::uint32_t bytes) noexcept {
    (void)addr;
    (void)data;
    (void)bytes;
    return 0;
}

__attribute__((weak)) std::uint8_t
inf_esc_core_bootloader_flash_read_byte(std::uint32_t addr) noexcept {
    (void)addr;
    return 0xFFu;
}

// Standard IEEE CRC32 (reflected, poly 0xEDB88420), no initial/final
// complement here — the handler seeds 0xFFFFFFFF and complements the
// result, matching the host tool. Weak so a board can drop in HW CRC.
__attribute__((weak)) std::uint32_t
inf_esc_core_bootloader_crc32(std::uint32_t crc,
                              const std::uint8_t* data,
                              std::uint32_t bytes) noexcept {
    if (data == nullptr) {
        return crc;
    }
    for (std::uint32_t i = 0u; i < bytes; ++i) {
        crc ^= data[i];
        for (int k = 0; k < 8; ++k) {
            crc = (crc >> 1) ^ (0xEDB88420u & (0u - (crc & 1u)));
        }
    }
    return crc;
}

}  // extern "C"

namespace {

constexpr std::uint8_t kStatusReady = 0u;
constexpr std::uint8_t kStatusErased = 1u;
constexpr std::uint8_t kStatusWriting = 2u;
constexpr std::uint8_t kStatusVerified = 3u;
constexpr std::uint8_t kStatusJumpRequested = 4u;
constexpr std::uint8_t kStatusError = 5u;

constexpr std::uint32_t kErrorNone = 0u;
constexpr std::uint32_t kErrorProtocol = 1u;
constexpr std::uint32_t kErrorFlashErase = 3u;
constexpr std::uint32_t kErrorFlashWrite = 4u;
constexpr std::uint32_t kErrorVerifyLength = 5u;
constexpr std::uint32_t kErrorVerifyChecksum = 6u;
constexpr std::uint32_t kErrorWriteNotErased = 7u;
constexpr std::uint32_t kErrorPacketTooLarge = 8u;
constexpr std::uint32_t kErrorIdentityRequired = 9u;
constexpr std::uint32_t kErrorJumpUnverified = 11u;

constexpr std::uint32_t kCommandMaskAll =
    (1u << 0u) | (1u << 1u) | (1u << 2u) | (1u << 3u) | (1u << 4u) |
    (1u << 5u) | (1u << 6u) | (1u << 7u) | (1u << 8u);
constexpr std::uint32_t kCapabilityFlagUpdateTransportEnabled = 1u << 0u;
constexpr std::uint32_t kCapabilityFlagSingleSlotLatch = 1u << 2u;

constexpr std::uint32_t kTransportMask =
    static_cast<std::uint32_t>(INF_ESC_CORE_BOOT_TRANSPORT_MASK);
constexpr std::uint32_t kProtocolRevision =
    static_cast<std::uint32_t>(INF_ESC_CORE_BOOT_PROTOCOL_REVISION);
constexpr std::uint32_t kMaxTransferBytes =
    static_cast<std::uint32_t>(INF_ESC_CORE_BOOT_MAX_TRANSFER_BYTES);
constexpr std::uint32_t kTimeoutMs =
    static_cast<std::uint32_t>(INF_ESC_CORE_BOOT_TIMEOUT_MS);
constexpr std::uint32_t kBoardFamilyId = 0u;
constexpr std::uint32_t kBoardVariantId = 0u;
constexpr std::uint32_t kHardwareRevision = 0u;

constexpr std::uint32_t kNativePacketBytesMax = 5u + kMaxTransferBytes + 1u;
constexpr std::uint32_t kNativeResponsePayloadBytesMax = 1024u;

constexpr std::array<std::uint8_t, 2> kNativePrefix{{'I', 'N'}};

enum class NativeCommand : std::uint8_t {
    Identify = 0x01,
    Capabilities = 0x02,
    Status = 0x03,
    Params = 0x04,
    Headers = 0x05,
    Erase = 0x06,
    Write = 0x07,
    Verify = 0x08,
    Jump = 0x09,
};

struct NativePacketView {
    NativeCommand command;
    const std::uint8_t* payload;
    std::uint32_t payload_bytes;
};

struct Context {
    std::uint32_t transfer_bytes_written = 0u;
    std::uint32_t last_error_code = 0u;
    std::uint8_t status_code = kStatusReady;
    bool update_in_progress = false;
    bool jump_requested = false;
    bool layout_loaded = false;
    boot_api::BootloaderFlashLayout layout{};
};

Context g_ctx{};

std::uint8_t parse_nibble(char ch) noexcept {
    if (ch >= '0' && ch <= '9') { return static_cast<std::uint8_t>(ch - '0'); }
    if (ch >= 'a' && ch <= 'f') { return static_cast<std::uint8_t>(ch - 'a' + 10); }
    if (ch >= 'A' && ch <= 'F') { return static_cast<std::uint8_t>(ch - 'A' + 10); }
    return 0u;
}

bool parse_uuid_hex_runtime(const char* hex,
                            std::array<std::uint8_t, 16>& out) noexcept {
    if (!hex) {
        return false;
    }
    for (std::size_t i = 0u; i < 32u; ++i) {
        if (hex[i] == '\0') {
            return false;
        }
    }
    for (std::size_t i = 0u; i < out.size(); ++i) {
        out[i] = static_cast<std::uint8_t>(
            (parse_nibble(hex[i * 2u]) << 4u) | parse_nibble(hex[i * 2u + 1u]));
    }
    return true;
}

// Namespace-scope, constant-initialised — no function-local guarded static,
// so the boot image does not pull the C++ static-init guard machinery (and
// the heap _sbrk chain it drags in) into the EBOOT slot.
std::array<std::uint8_t, 16> g_board_uuid{};
bool g_board_uuid_resolved = false;

const std::array<std::uint8_t, 16>& board_uuid_runtime_bytes() noexcept {
    if (!g_board_uuid_resolved) {
        (void)parse_uuid_hex_runtime(
            INF_ESC_CORE_BOOT_STR(INF_ESC_CORE_BOOT_BOARD_UUID_HEX), g_board_uuid);
        std::array<std::uint8_t, 16> override{};
        if (parse_uuid_hex_runtime(
                inf_esc_core_bootloader_runtime_board_uuid_hex(), override)) {
            g_board_uuid = override;
        }
        g_board_uuid_resolved = true;
    }
    return g_board_uuid;
}

void ensure_layout(Context& ctx) noexcept {
    if (ctx.layout_loaded) {
        return;
    }
    inf_esc_core_bootloader_get_flash_layout(&ctx.layout);
    ctx.layout_loaded = true;
}

std::uint8_t native_checksum(const std::uint8_t* payload,
                             std::uint32_t bytes) noexcept {
    std::uint32_t sum = 0u;
    for (std::uint32_t i = 0u; i < bytes; ++i) {
        sum += payload[i];
    }
    return static_cast<std::uint8_t>(sum & 0xFFu);
}

void set_status(Context& ctx, std::uint8_t status, std::uint32_t error) noexcept {
    ctx.status_code = status;
    ctx.last_error_code = error;
}

std::uint32_t build_text_payload(const char* text,
                                 std::uint8_t* out,
                                 std::uint32_t capacity) noexcept {
    if (!out || !text) {
        return 0u;
    }
    std::uint32_t i = 0u;
    while (text[i] != '\0' && i + 1u < capacity) {
        out[i] = static_cast<std::uint8_t>(text[i]);
        ++i;
    }
    if (i < capacity) {
        out[i] = 0u;
        return i;
    }
    return capacity;
}

void write_u32_le(std::uint8_t* out, std::uint32_t value) noexcept {
    out[0] = static_cast<std::uint8_t>(value & 0xFFu);
    out[1] = static_cast<std::uint8_t>((value >> 8u) & 0xFFu);
    out[2] = static_cast<std::uint8_t>((value >> 16u) & 0xFFu);
    out[3] = static_cast<std::uint8_t>((value >> 24u) & 0xFFu);
}

std::uint32_t read_u32_le(const std::uint8_t* in) noexcept {
    return static_cast<std::uint32_t>(in[0]) |
           (static_cast<std::uint32_t>(in[1]) << 8u) |
           (static_cast<std::uint32_t>(in[2]) << 16u) |
           (static_cast<std::uint32_t>(in[3]) << 24u);
}

std::uint32_t build_identify_payload(std::uint8_t* out,
                                     std::uint32_t capacity) noexcept {
    if (!out || capacity < 32u) {
        return 0u;
    }
    write_u32_le(out + 0u, kBoardFamilyId);
    write_u32_le(out + 4u, kBoardVariantId);
    write_u32_le(out + 8u, kHardwareRevision);
    write_u32_le(out + 12u, kProtocolRevision);
    const auto& uuid = board_uuid_runtime_bytes();
    std::memcpy(out + 16u, uuid.data(), uuid.size());
    return 32u;
}

std::uint32_t build_capabilities_payload(std::uint8_t* out,
                                         std::uint32_t capacity) noexcept {
    if (!out || capacity < 24u) {
        return 0u;
    }
    std::uint32_t capability_flags = kCapabilityFlagSingleSlotLatch;
    if (kTransportMask != 0u) {
        capability_flags |= kCapabilityFlagUpdateTransportEnabled;
    }
    write_u32_le(out + 0u, kTransportMask);
    write_u32_le(out + 4u, kCommandMaskAll);
    write_u32_le(out + 8u, capability_flags);
    write_u32_le(out + 12u, kProtocolRevision);
    write_u32_le(out + 16u, kMaxTransferBytes);
    write_u32_le(out + 20u, kTimeoutMs);
    return 24u;
}

std::uint32_t build_status_payload(Context& ctx,
                                   std::uint8_t* out,
                                   std::uint32_t capacity) noexcept {
    if (!out || capacity < 16u) {
        return 0u;
    }
    boot_api::BootloaderState state{};
    inf_esc_core_bootloader_get_state(&state);
    out[0] = ctx.status_code;
    out[1] = state.active_slot;
    out[2] = state.health_a;
    out[3] = state.pending;
    write_u32_le(out + 4u, ctx.last_error_code);
    write_u32_le(out + 8u, ctx.transfer_bytes_written);
    write_u32_le(out + 12u, state.run_count_a);
    return 16u;
}

std::uint32_t build_params_payload(Context& ctx,
                                   std::uint8_t* out,
                                   std::uint32_t capacity) noexcept {
    if (!out || capacity < 24u) {
        return 0u;
    }
    ensure_layout(ctx);
    write_u32_le(out + 0u, 0u);   // storage_kind (none — Core lane has no cfg)
    write_u32_le(out + 4u, 0u);   // erase_block_bytes
    write_u32_le(out + 8u, 0u);   // record_bytes
    write_u32_le(out + 12u, 1u);  // format_revision
    write_u32_le(out + 16u, 0u);  // flags
    write_u32_le(out + 20u, ctx.layout.cfg_bytes);
    return 24u;
}

bool identity_gate_pass() noexcept {
#ifdef INF_ESC_CORE_BOOT_IDENTITY_REQUIRED
    const auto& uuid = board_uuid_runtime_bytes();
    for (std::size_t i = 0u; i < uuid.size(); ++i) {
        if (uuid[i] != 0u) {
            return true;
        }
    }
    return false;
#else
    return true;
#endif
}

std::uint32_t update_flow_gate(Context& ctx,
                               std::uint8_t* out,
                               std::uint32_t capacity) noexcept {
    if (!identity_gate_pass()) {
        set_status(ctx, kStatusError, kErrorIdentityRequired);
        return build_text_payload("error=identity_required", out, capacity);
    }
    return 0u;
}

std::uint32_t handle_erase(Context& ctx,
                           std::uint8_t* out,
                           std::uint32_t capacity) noexcept {
    const std::uint32_t gate = update_flow_gate(ctx, out, capacity);
    if (gate != 0u) {
        return gate;
    }
    ensure_layout(ctx);
    if (inf_esc_core_bootloader_flash_erase(ctx.layout.appa_base,
                                            ctx.layout.appa_bytes) != 0) {
        set_status(ctx, kStatusError, kErrorFlashErase);
        return build_text_payload("error=flash_erase", out, capacity);
    }
    ctx.transfer_bytes_written = 0u;
    ctx.update_in_progress = true;
    set_status(ctx, kStatusErased, kErrorNone);
    return build_text_payload("ok", out, capacity);
}

std::uint32_t handle_write(Context& ctx,
                           const std::uint8_t* payload,
                           std::uint32_t payload_bytes,
                           std::uint8_t* out,
                           std::uint32_t capacity) noexcept {
    const std::uint32_t gate = update_flow_gate(ctx, out, capacity);
    if (gate != 0u) {
        return gate;
    }
    if (!ctx.update_in_progress) {
        set_status(ctx, kStatusError, kErrorWriteNotErased);
        return build_text_payload("error=not_erased", out, capacity);
    }
    if (payload == nullptr || payload_bytes < 4u) {
        set_status(ctx, kStatusError, kErrorProtocol);
        return build_text_payload("error=write_payload", out, capacity);
    }
    ensure_layout(ctx);
    const std::uint32_t offset = read_u32_le(payload);
    const std::uint8_t* data = payload + 4u;
    const std::uint32_t bytes = payload_bytes - 4u;
    if (offset > ctx.layout.appa_bytes || bytes > (ctx.layout.appa_bytes - offset)) {
        set_status(ctx, kStatusError, kErrorVerifyLength);
        return build_text_payload("error=write_overflow", out, capacity);
    }
    if (inf_esc_core_bootloader_flash_write(ctx.layout.appa_base + offset,
                                            data, bytes) != 0) {
        set_status(ctx, kStatusError, kErrorFlashWrite);
        return build_text_payload("error=flash_write", out, capacity);
    }
    ctx.transfer_bytes_written = offset + bytes;
    set_status(ctx, kStatusWriting, kErrorNone);
    return build_text_payload("ok", out, capacity);
}

std::uint32_t handle_verify(Context& ctx,
                            const std::uint8_t* payload,
                            std::uint32_t payload_bytes,
                            std::uint8_t* out,
                            std::uint32_t capacity) noexcept {
    const std::uint32_t gate = update_flow_gate(ctx, out, capacity);
    if (gate != 0u) {
        return gate;
    }
    if (payload == nullptr || payload_bytes < 8u) {
        set_status(ctx, kStatusError, kErrorProtocol);
        return build_text_payload("error=verify_payload", out, capacity);
    }
    ensure_layout(ctx);
    const std::uint32_t bytes = read_u32_le(payload);
    const std::uint32_t expected_crc = read_u32_le(payload + 4u);
    if (bytes > ctx.layout.appa_bytes) {
        set_status(ctx, kStatusError, kErrorVerifyLength);
        return build_text_payload("error=verify_length", out, capacity);
    }
    std::uint32_t crc = 0xFFFFFFFFu;
    for (std::uint32_t i = 0u; i < bytes; ++i) {
        const std::uint8_t b =
            inf_esc_core_bootloader_flash_read_byte(ctx.layout.appa_base + i);
        crc = inf_esc_core_bootloader_crc32(crc, &b, 1u);
    }
    crc = ~crc;
    if (crc != expected_crc) {
        set_status(ctx, kStatusError, kErrorVerifyChecksum);
        return build_text_payload("error=verify_crc", out, capacity);
    }
    ctx.update_in_progress = false;
    set_status(ctx, kStatusVerified, kErrorNone);
    return build_text_payload("ok", out, capacity);
}

std::uint32_t handle_jump(Context& ctx,
                          std::uint8_t* out,
                          std::uint32_t capacity) noexcept {
    const std::uint32_t gate = update_flow_gate(ctx, out, capacity);
    if (gate != 0u) {
        return gate;
    }
    // Only jump once this session produced a verified image.
    if (ctx.status_code != kStatusVerified) {
        set_status(ctx, kStatusError, kErrorJumpUnverified);
        return build_text_payload("error=jump_unverified", out, capacity);
    }
    ctx.jump_requested = true;
    set_status(ctx, kStatusJumpRequested, kErrorNone);
    return build_text_payload("ok", out, capacity);
}

bool decode_native_packet(const std::uint8_t* bytes,
                          std::uint32_t length,
                          NativePacketView* out) noexcept {
    if (!bytes || !out || length < 6u) {
        return false;
    }
    if (bytes[0] != kNativePrefix[0] || bytes[1] != kNativePrefix[1]) {
        return false;
    }
    const std::uint32_t payload_len =
        static_cast<std::uint32_t>(bytes[3]) |
        (static_cast<std::uint32_t>(bytes[4]) << 8u);
    if (5u + payload_len + 1u != length) {
        return false;
    }
    if (bytes[length - 1u] != native_checksum(bytes + 2u, length - 3u)) {
        return false;
    }
    out->command = static_cast<NativeCommand>(bytes[2]);
    out->payload = bytes + 5u;
    out->payload_bytes = payload_len;
    return true;
}

std::uint32_t encode_native_packet(NativeCommand command,
                                   const std::uint8_t* payload,
                                   std::uint32_t payload_bytes,
                                   std::uint8_t* out,
                                   std::uint32_t capacity) noexcept {
    const std::uint32_t total = 5u + payload_bytes + 1u;
    if (!out || capacity < total) {
        return 0u;
    }
    out[0] = kNativePrefix[0];
    out[1] = kNativePrefix[1];
    out[2] = static_cast<std::uint8_t>(command);
    out[3] = static_cast<std::uint8_t>(payload_bytes & 0xFFu);
    out[4] = static_cast<std::uint8_t>((payload_bytes >> 8u) & 0xFFu);
    if (payload_bytes > 0u && payload) {
        std::memcpy(out + 5u, payload, payload_bytes);
    }
    out[5u + payload_bytes] = native_checksum(out + 2u, 3u + payload_bytes);
    return total;
}

std::uint32_t handle_native_command(Context& ctx,
                                    NativePacketView packet,
                                    std::uint8_t* out,
                                    std::uint32_t capacity) noexcept {
    switch (packet.command) {
        case NativeCommand::Identify:
            return build_identify_payload(out, capacity);
        case NativeCommand::Capabilities:
            return build_capabilities_payload(out, capacity);
        case NativeCommand::Headers:
            return inf_esc_core_bootloader_export_header_family(out, capacity);
        case NativeCommand::Status:
            return build_status_payload(ctx, out, capacity);
        case NativeCommand::Params:
            return build_params_payload(ctx, out, capacity);
        case NativeCommand::Erase:
            return handle_erase(ctx, out, capacity);
        case NativeCommand::Write:
            return handle_write(ctx, packet.payload, packet.payload_bytes, out, capacity);
        case NativeCommand::Verify:
            return handle_verify(ctx, packet.payload, packet.payload_bytes, out, capacity);
        case NativeCommand::Jump:
            return handle_jump(ctx, out, capacity);
        default:
            set_status(ctx, kStatusError, kErrorProtocol);
            return build_text_payload("error=unknown_command", out, capacity);
    }
}

std::uint32_t handle_native_packet_impl(Context& ctx,
                                        const std::uint8_t* packet_bytes,
                                        std::uint32_t packet_len,
                                        std::uint8_t* out_packet,
                                        std::uint32_t out_capacity) noexcept {
    NativePacketView packet{};
    if (!decode_native_packet(packet_bytes, packet_len, &packet)) {
        set_status(ctx, kStatusError, kErrorProtocol);
        return 0u;
    }
    std::uint8_t payload[kNativeResponsePayloadBytesMax]{};
    const std::uint32_t payload_bytes = handle_native_command(
        ctx, packet, payload, static_cast<std::uint32_t>(sizeof(payload)));
    return encode_native_packet(packet.command, payload, payload_bytes,
                                out_packet, out_capacity);
}

void run_native_transport_loop(Context& ctx) noexcept {
    std::uint8_t packet[kNativePacketBytesMax]{};
    std::uint32_t packet_len = 0u;
    std::uint32_t expected_len = 0u;

    for (;;) {
        std::uint8_t byte = 0u;
        if (inf_esc_core_bootloader_transport_try_read_byte(&byte) == 0) {
            if (ctx.jump_requested) {
                inf_esc_core_bootloader_transport_on_jump_requested();
            }
            inf_esc_core_bootloader_transport_idle();
            continue;
        }
        if (packet_len >= sizeof(packet)) {
            packet_len = 0u;
            expected_len = 0u;
            set_status(ctx, kStatusError, kErrorPacketTooLarge);
            continue;
        }
        packet[packet_len++] = byte;
        if (packet_len == 5u) {
            expected_len = 5u +
                (static_cast<std::uint32_t>(packet[3]) |
                 (static_cast<std::uint32_t>(packet[4]) << 8u)) +
                1u;
            if (expected_len > sizeof(packet)) {
                packet_len = 0u;
                expected_len = 0u;
                set_status(ctx, kStatusError, kErrorPacketTooLarge);
            }
        }
        if (expected_len == 0u || packet_len < expected_len) {
            continue;
        }
        std::uint8_t response[5u + kNativeResponsePayloadBytesMax + 1u]{};
        const std::uint32_t response_bytes = handle_native_packet_impl(
            ctx, packet, packet_len, response,
            static_cast<std::uint32_t>(sizeof(response)));
        if (response_bytes > 0u) {
            (void)inf_esc_core_bootloader_transport_write_bytes(response, response_bytes);
        }
        packet_len = 0u;
        expected_len = 0u;
    }
}

}  // namespace

extern "C" {

std::uint32_t inf_esc_core_bootloader_handle_native_packet(
    const std::uint8_t* packet_bytes,
    std::uint32_t packet_len,
    std::uint8_t* out_packet,
    std::uint32_t out_capacity) noexcept {
    return handle_native_packet_impl(g_ctx, packet_bytes, packet_len,
                                     out_packet, out_capacity);
}

void inf_esc_core_bootloader_run_forever() noexcept {
    run_native_transport_loop(g_ctx);
}

}  // extern "C"
