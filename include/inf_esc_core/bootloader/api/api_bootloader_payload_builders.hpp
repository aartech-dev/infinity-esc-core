#pragma once
/**
 * @file api_bootloader_payload_builders.hpp
 * @brief Canonical builders for the bootloader header family.
 *
 * Pure inline functions that construct the wire-stable header records
 * and payloads declared in api_bootloader_headers.hpp. Any board / MCU
 * repository consumes these helpers instead of carrying duplicated
 * record-construction logic.
 *
 * Design rules:
 *  - No board-specific magic, no licensed state, no flash IO.
 *  - Every helper takes its variable bytes (layout, identity, state) as
 *    arguments and returns a struct from api_bootloader_headers.hpp.
 *  - exported_header_family_bytes() and export_header_family() compute
 *    the canonical 10-record stream order (Image, Signature +
 *    ImageSecurityPayloadV1, BoardIdentity + BoardAuthorityPayloadV1,
 *    FlashLayout, VectorRelocation, ParameterStorage,
 *    ProtocolCapability, UpdateState).
 *  - ABI of the records is owned by api_bootloader_headers.hpp and
 *    stays frozen at v1; this header only assembles values into those
 *    records.
 *
 * [placeholder-version: api_bootloader_payload_builders.hpp v3]
 */

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include <inf_esc_core/bootloader/api/api_bootloader.hpp>
#include <inf_esc_core/bootloader/api/api_bootloader_headers.hpp>

namespace inf_esc_core::bootloader::api {

// ---------------------------------------------------------------------------
// Stream cursor helper.
// ---------------------------------------------------------------------------
template <typename T>
inline void append_header(std::uint8_t*& cursor, const T& header) noexcept {
    std::memcpy(cursor, &header, sizeof(T));
    cursor += sizeof(T);
}

template <typename T>
inline void append_payload(std::uint8_t*& cursor, const T& payload) noexcept {
    std::memcpy(cursor, &payload, sizeof(T));
    cursor += sizeof(T);
}

// ---------------------------------------------------------------------------
// Static byte budget for the canonical 10-record stream emitted by
// export_header_family() below.
// ---------------------------------------------------------------------------
inline constexpr std::uint32_t exported_header_family_bytes() noexcept {
    return static_cast<std::uint32_t>(
        sizeof(ImageHeader) +
        sizeof(SignatureHeader) +
        sizeof(ImageSecurityPayloadV1) +
        sizeof(BoardIdentityHeader) +
        sizeof(BoardAuthorityPayloadV1) +
        sizeof(FlashLayoutHeader) +
        sizeof(VectorRelocationHeader) +
        sizeof(ParameterStorageHeader) +
        sizeof(ProtocolCapabilityHeader) +
        sizeof(UpdateStateHeader));
}

// ---------------------------------------------------------------------------
// Per-record builders. All take parameters from the caller (board /
// downstream extension layer).
// ---------------------------------------------------------------------------

inline constexpr ImageHeader build_image_header(const BootloaderFlashLayout& layout,
                                      std::uint32_t image_id,
                                      std::uint32_t image_version,
                                      std::uint32_t verification_flags) noexcept {
    return ImageHeader{
        make_header_prefix(BootloaderHeaderKind::Image,
                           1u,
                           sizeof(ImageHeader),
                           0u,
                           verification_flags),
        image_id,
        layout.appa_base,
        layout.appa_bytes,
        layout.appa_base + layout.vtor_app_offset,
        layout.appa_base + 0x100u,
        0u,
        image_version,
    };
}

inline constexpr SignatureHeader build_signature_header(const BootloaderFlashLayout& layout,
                                              const ImageSecurityPayloadV1& payload,
                                              std::uint32_t signature_kind,
                                              std::uint32_t key_id) noexcept {
    constexpr std::uint32_t kPayloadBytes = sizeof(ImageSecurityPayloadV1);
    return SignatureHeader{
        make_header_prefix(BootloaderHeaderKind::Signature,
                           1u,
                           sizeof(SignatureHeader) + kPayloadBytes,
                           kPayloadBytes),
        signature_kind,
        key_id,
        layout.appa_base,
        layout.appa_bytes,
        0u,
        0u,
        payload.verification_flags,
    };
}

inline constexpr BoardIdentityHeader build_board_identity_header(std::uint32_t board_family_id,
                                                       std::uint32_t board_variant_id,
                                                       std::uint32_t hardware_revision,
                                                       std::uint32_t compatibility_flags,
                                                       const std::uint8_t (&board_uuid)[16]) noexcept {
    constexpr std::uint32_t kPayloadBytes = sizeof(BoardAuthorityPayloadV1);
    BoardIdentityHeader h{
        make_header_prefix(BootloaderHeaderKind::BoardIdentity,
                           1u,
                           sizeof(BoardIdentityHeader) + kPayloadBytes,
                           kPayloadBytes),
        board_family_id,
        board_variant_id,
        hardware_revision,
        compatibility_flags,
        {},
    };
    // constexpr-friendly byte copy (std::memcpy is not constexpr).
    for (std::size_t i = 0; i < sizeof(h.board_uuid); ++i) {
        h.board_uuid[i] = board_uuid[i];
    }
    return h;
}

inline constexpr FlashLayoutHeader build_flash_layout_header(const BootloaderFlashLayout& layout) noexcept {
    return FlashLayoutHeader{
        make_header_prefix(BootloaderHeaderKind::FlashLayout,
                           1u,
                           sizeof(FlashLayoutHeader),
                           0u),
        layout.flash_base,
        layout.flash_bytes,
        layout.page_bytes,
        layout.bl_base,
        layout.bl_bytes,
        layout.appa_base,
        layout.appa_bytes,
        layout.cfg_base,
        layout.cfg_bytes,
        layout.vtor_app_offset,
    };
}

inline constexpr VectorRelocationHeader build_vector_header(const BootloaderFlashLayout& layout,
                                                  std::uint32_t vector_alignment_bytes,
                                                  std::uint32_t policy_id,
                                                  std::uint32_t symbol_mask) noexcept {
    return VectorRelocationHeader{
        make_header_prefix(BootloaderHeaderKind::VectorRelocation,
                           1u,
                           sizeof(VectorRelocationHeader),
                           0u),
        layout.appa_base + layout.vtor_app_offset,
        layout.appa_base + 0x100u,
        vector_alignment_bytes,
        layout.vtor_app_offset,
        policy_id,
        symbol_mask,
    };
}

inline constexpr ParameterStorageHeader build_parameter_storage_header(std::uint32_t storage_base,
                                                             std::uint32_t storage_bytes,
                                                             std::uint32_t erase_block_bytes,
                                                             std::uint32_t record_bytes,
                                                             std::uint32_t format_revision,
                                                             std::uint32_t storage_flags) noexcept {
    return ParameterStorageHeader{
        make_header_prefix(BootloaderHeaderKind::ParameterStorage,
                           1u,
                           sizeof(ParameterStorageHeader),
                           0u),
        storage_base,
        storage_bytes,
        erase_block_bytes,
        record_bytes,
        format_revision,
        storage_flags,
    };
}

inline constexpr ProtocolCapabilityHeader build_protocol_capability_header(std::uint32_t transport_mask,
                                                                 std::uint32_t command_mask,
                                                                 std::uint32_t capability_flags,
                                                                 std::uint32_t protocol_revision,
                                                                 std::uint32_t max_transfer_bytes,
                                                                 std::uint32_t timeout_ms) noexcept {
    return ProtocolCapabilityHeader{
        make_header_prefix(BootloaderHeaderKind::ProtocolCapability,
                           1u,
                           sizeof(ProtocolCapabilityHeader),
                           0u),
        transport_mask,
        command_mask,
        capability_flags,
        protocol_revision,
        max_transfer_bytes,
        timeout_ms,
    };
}

// UpdateStateHeader carries the active slot's state. Core builds are
// single-slot; active_slot is always AppA.
inline constexpr UpdateStateHeader build_update_state_header(const BootloaderState& state,
                                                   std::uint32_t pending_slot = 0u,
                                                   std::uint32_t failure_count = 0u,
                                                   std::uint32_t monotonic_counter = 0u,
                                                   std::uint32_t last_error_code = 0u) noexcept {
    return UpdateStateHeader{
        make_header_prefix(BootloaderHeaderKind::UpdateState,
                           1u,
                           sizeof(UpdateStateHeader),
                           0u),
        static_cast<std::uint32_t>(state.pending),
        static_cast<std::uint32_t>(state.active_slot),
        pending_slot,
        static_cast<std::uint32_t>(state.health_a),
        failure_count,
        state.run_count_a,
        monotonic_counter,
        last_error_code,
    };
}

// ---------------------------------------------------------------------------
// Default-anonymous payload builders. Boards may override or layer on top.
// ---------------------------------------------------------------------------

inline constexpr ImageSecurityPayloadV1 make_anonymous_image_security_payload() noexcept {
    ImageSecurityPayloadV1 payload{};
    payload.contract_revision = kIdentitySecurityContractRevisionV1;
    payload.checksum_kind = kImageChecksumKindCrc32;
    payload.hash_kind = kImageHashKindSha256;
    payload.verification_flags = kVerificationFlagSecurityReviewRequired;
    payload.binding_policy = static_cast<std::uint32_t>(BootloaderBindingPolicy::Unrestricted);
    payload.issuer_identity = 0u;
    payload.owner_authority_kind = kAuthorityKindNone;
    payload.inspection_authority_kind = kAuthorityKindNone;
    return payload;
}

inline constexpr BoardAuthorityPayloadV1 make_anonymous_board_authority_payload(std::uint32_t board_family_id,
                                                                     std::uint32_t board_variant_id) noexcept {
    BoardAuthorityPayloadV1 payload{};
    payload.contract_revision = kIdentitySecurityContractRevisionV1;
    payload.board_family_id = board_family_id;
    payload.board_variant_id = board_variant_id;
    payload.binding_policy = static_cast<std::uint32_t>(BootloaderBindingPolicy::Unrestricted);
    payload.authority_flags = kVerificationFlagSecurityReviewRequired;
    return payload;
}

// ---------------------------------------------------------------------------
// Canonical export driver. Boards call this with their concrete inputs.
// Returns the number of bytes written to out_bytes, or
// exported_header_family_bytes() if capacity is too small.
// ---------------------------------------------------------------------------

struct ExportedHeaderFamilyInputs {
    BootloaderFlashLayout layout;
    BootloaderState state;
    std::uint32_t board_family_id;
    std::uint32_t board_variant_id;
    std::uint32_t hardware_revision;
    std::uint32_t board_compatibility_flags;
    std::uint8_t board_uuid[16];
    std::uint32_t image_id;
    std::uint32_t image_version;
    std::uint32_t signature_kind;
    std::uint32_t signature_key_id;
    std::uint32_t vector_alignment_bytes;
    std::uint32_t vector_policy_id;
    std::uint32_t vector_symbol_mask;
    std::uint32_t parameter_storage_base;
    std::uint32_t parameter_storage_bytes;
    std::uint32_t parameter_erase_block_bytes;
    std::uint32_t parameter_record_bytes;
    std::uint32_t parameter_format_revision;
    std::uint32_t parameter_storage_flags;
    std::uint32_t protocol_transport_mask;
    std::uint32_t protocol_command_mask;
    std::uint32_t protocol_capability_flags;
    std::uint32_t protocol_revision;
    std::uint32_t protocol_max_transfer_bytes;
    std::uint32_t protocol_timeout_ms;
    std::uint32_t pending_slot;
    std::uint32_t failure_count;
    std::uint32_t monotonic_counter;
    std::uint32_t last_error_code;
    ImageSecurityPayloadV1 image_security_payload;
    BoardAuthorityPayloadV1 board_authority_payload;
};

// constexpr-friendly byte append: copies sizeof(T) bytes from `value`
// into `dest` starting at `offset`, advances offset. Uses std::bit_cast
// (constexpr in C++20) so the function evaluates at compile time when
// inputs are constexpr — that is what lets boards build their wire
// header family as a `static constexpr std::array<u8, N>` placed into
// a flash linker section via `[[gnu::section(...)]]`.
template <typename T>
inline constexpr void append_bytes(std::array<std::uint8_t, exported_header_family_bytes()>& dest,
                                   std::size_t& offset,
                                   const T& value) noexcept {
    static_assert(std::is_trivially_copyable_v<T>,
                  "header / payload type must be trivially copyable");
    const auto bytes = std::bit_cast<std::array<std::uint8_t, sizeof(T)>>(value);
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        dest[offset + i] = bytes[i];
    }
    offset += sizeof(T);
}

// Compile-time builder: returns the canonical header-family wire byte
// stream as `std::array<u8, exported_header_family_bytes()>`. Boards
// declare the array as `[[gnu::section(".bootloader_headers"), gnu::used]]
// inline constexpr auto kBootloaderHeaderFamilyImage = make_header_family_bytes(in);`
// to embed the records directly into the firmware/bootloader image at
// a known flash offset, so an external programmer can dump the headers
// straight from the chip without booting it.
inline constexpr std::array<std::uint8_t, exported_header_family_bytes()>
make_header_family_bytes(const ExportedHeaderFamilyInputs& in) noexcept {
    std::array<std::uint8_t, exported_header_family_bytes()> dest{};
    std::size_t offset = 0;
    append_bytes(dest, offset, build_image_header(
        in.layout, in.image_id, in.image_version,
        in.image_security_payload.verification_flags));
    append_bytes(dest, offset, build_signature_header(
        in.layout, in.image_security_payload,
        in.signature_kind, in.signature_key_id));
    append_bytes(dest, offset, in.image_security_payload);
    append_bytes(dest, offset, build_board_identity_header(
        in.board_family_id, in.board_variant_id, in.hardware_revision,
        in.board_compatibility_flags, in.board_uuid));
    append_bytes(dest, offset, in.board_authority_payload);
    append_bytes(dest, offset, build_flash_layout_header(in.layout));
    append_bytes(dest, offset, build_vector_header(
        in.layout, in.vector_alignment_bytes,
        in.vector_policy_id, in.vector_symbol_mask));
    append_bytes(dest, offset, build_parameter_storage_header(
        in.parameter_storage_base, in.parameter_storage_bytes,
        in.parameter_erase_block_bytes, in.parameter_record_bytes,
        in.parameter_format_revision, in.parameter_storage_flags));
    append_bytes(dest, offset, build_protocol_capability_header(
        in.protocol_transport_mask, in.protocol_command_mask,
        in.protocol_capability_flags, in.protocol_revision,
        in.protocol_max_transfer_bytes, in.protocol_timeout_ms));
    append_bytes(dest, offset, build_update_state_header(
        in.state, in.pending_slot, in.failure_count,
        in.monotonic_counter, in.last_error_code));
    return dest;
}

inline std::uint32_t export_header_family(const ExportedHeaderFamilyInputs& in,
                                          std::uint8_t* out_bytes,
                                          std::uint32_t capacity_bytes) noexcept {
    const std::uint32_t required_bytes = exported_header_family_bytes();
    if (!out_bytes || capacity_bytes < required_bytes) {
        return required_bytes;
    }

    std::uint8_t* cursor = out_bytes;
    append_header(cursor, build_image_header(
        in.layout, in.image_id, in.image_version,
        in.image_security_payload.verification_flags));
    append_header(cursor, build_signature_header(
        in.layout, in.image_security_payload,
        in.signature_kind, in.signature_key_id));
    append_payload(cursor, in.image_security_payload);
    append_header(cursor, build_board_identity_header(
        in.board_family_id, in.board_variant_id, in.hardware_revision,
        in.board_compatibility_flags, in.board_uuid));
    append_payload(cursor, in.board_authority_payload);
    append_header(cursor, build_flash_layout_header(in.layout));
    append_header(cursor, build_vector_header(
        in.layout, in.vector_alignment_bytes,
        in.vector_policy_id, in.vector_symbol_mask));
    append_header(cursor, build_parameter_storage_header(
        in.parameter_storage_base, in.parameter_storage_bytes,
        in.parameter_erase_block_bytes, in.parameter_record_bytes,
        in.parameter_format_revision, in.parameter_storage_flags));
    append_header(cursor, build_protocol_capability_header(
        in.protocol_transport_mask, in.protocol_command_mask,
        in.protocol_capability_flags, in.protocol_revision,
        in.protocol_max_transfer_bytes, in.protocol_timeout_ms));
    append_header(cursor, build_update_state_header(
        in.state, in.pending_slot, in.failure_count,
        in.monotonic_counter, in.last_error_code));
    return required_bytes;
}

} // namespace inf_esc_core::bootloader::api
