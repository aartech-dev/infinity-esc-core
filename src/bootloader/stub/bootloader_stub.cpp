/**
 * @file bootloader_stub.cpp
 * @brief Bootloader stub implementation for host or bring-up.
 *
 * [placeholder-version: bootloader_stub.cpp v1]
 */

#include <inf_esc_core/bootloader/api/api_bootloader.hpp>
#include <inf_esc_core/bootloader/api/api_bootloader_headers.hpp>

#include <array>
#include <cstring>

namespace boot_api = inf_esc_core::bootloader::api;
namespace header_api = inf_esc_core::bootloader::api;

namespace {

static boot_api::BootloaderState g_state{};
static bool g_loaded = false;
constexpr std::array<std::uint8_t, 16> kStubBoardUuid{
    0x00u, 0x11u, 0x22u, 0x33u, 0x44u, 0x55u, 0x66u, 0x77u,
    0x88u, 0x99u, 0xaau, 0xbbu, 0xccu, 0xddu, 0xeeu, 0xffu,
};

static boot_api::BootloaderFlashLayout default_flash_layout() noexcept {
    boot_api::BootloaderFlashLayout layout{};
    layout.flash_base = 0x08000000u;
    layout.flash_bytes = 0x00040000u;
    layout.page_bytes = 0x00000800u;
    layout.bl_base = 0x08000000u;
    layout.bl_bytes = 0x00002000u;
    layout.appa_base = 0x08002000u;
    layout.appa_bytes = 0x0001E000u;
    layout.appb_base = 0x08020000u;
    layout.appb_bytes = 0x0001E000u;
    layout.cfg_base = 0x0803E000u;
    layout.cfg_bytes = 0x00002000u;
    layout.vtor_app_offset = 0u;
    return layout;
}

static void bootloader_stub_init() {
    g_state = boot_api::BootloaderState{};
    g_state.magic = 0x42535431u;
    g_state.active_slot = static_cast<std::uint8_t>(boot_api::BootloaderSlot::AppA);
    g_state.pending = 0;
    g_state.health_a = 1;
    g_state.health_b = 1;
    g_state.run_count_a = 0;
    g_state.run_count_b = 0;
    g_state.crc = 0;
    g_loaded = true;
}

template <typename T>
static void append_header(std::uint8_t*& cursor, const T& header) noexcept {
    std::memcpy(cursor, &header, sizeof(T));
    cursor += sizeof(T);
}

template <typename T>
static void append_payload(std::uint8_t*& cursor, const T& payload) noexcept {
    std::memcpy(cursor, &payload, sizeof(T));
    cursor += sizeof(T);
}

static header_api::ImageHeader build_image_header(
    const boot_api::BootloaderFlashLayout& layout) noexcept {
    return header_api::ImageHeader{
        header_api::make_header_prefix(
            header_api::BootloaderHeaderKind::Image,
            1u,
            sizeof(header_api::ImageHeader),
            0u),
        1u,
        layout.appa_base,
        layout.appa_bytes,
        layout.appa_base + layout.vtor_app_offset,
        layout.appa_base + 0x100u,
        0x1234abcdu,
        1u,
    };
}

static header_api::ImageSecurityPayloadV1 build_signature_payload() noexcept {
    header_api::ImageSecurityPayloadV1 payload{
        header_api::kIdentitySecurityContractRevisionV1,
        header_api::kImageChecksumKindCrc32,
        header_api::kImageHashKindSha256,
        header_api::kVerificationFlagSignaturePresent |
            header_api::kVerificationFlagSignatureVerified |
            header_api::kVerificationFlagBoardUuidBound |
            header_api::kVerificationFlagOwnerAuthorityRequired,
        header_api::kBindingPolicySingleBoardUuid,
        0x01u,
        header_api::kAuthorityKindOwnerWriter,
        header_api::kAuthorityKindInspectionReader,
        {}
    };
    std::memset(payload.image_hash, 0x5a, sizeof(payload.image_hash));
    return payload;
}

static header_api::SignatureHeader build_signature_header(
    const boot_api::BootloaderFlashLayout& layout,
    const header_api::ImageSecurityPayloadV1& payload) noexcept {
    return header_api::SignatureHeader{
        header_api::make_header_prefix(
            header_api::BootloaderHeaderKind::Signature,
            1u,
            sizeof(header_api::SignatureHeader) + sizeof(header_api::ImageSecurityPayloadV1),
            sizeof(header_api::ImageSecurityPayloadV1),
            payload.verification_flags),
        1u,
        99u,
        layout.appa_base,
        layout.appa_bytes,
        layout.appa_base + layout.appa_bytes,
        64u,
        payload.verification_flags,
    };
}

static header_api::BoardAuthorityPayloadV1 build_board_authority_payload() noexcept {
    header_api::BoardAuthorityPayloadV1 payload{
        header_api::kIdentitySecurityContractRevisionV1,
        1u,
        1u,
        header_api::kBindingPolicySingleBoardUuid,
        0u,
        {},
        {},
        {},
    };
    std::memcpy(payload.owner_authority_uuid, kStubBoardUuid.data(), kStubBoardUuid.size());
    std::memcpy(payload.inspection_authority_uuid, kStubBoardUuid.data(), kStubBoardUuid.size());
    std::memcpy(payload.board_uuid, kStubBoardUuid.data(), kStubBoardUuid.size());
    return payload;
}

static header_api::BoardIdentityHeader build_board_identity_header(
    const header_api::BoardAuthorityPayloadV1& payload) noexcept {
    header_api::BoardIdentityHeader header{
        header_api::make_header_prefix(
            header_api::BootloaderHeaderKind::BoardIdentity,
            1u,
            sizeof(header_api::BoardIdentityHeader) + sizeof(header_api::BoardAuthorityPayloadV1),
            sizeof(header_api::BoardAuthorityPayloadV1),
            payload.authority_flags),
        1u,
        1u,
        1u,
        0u,
        {},
    };
    std::memcpy(header.board_uuid, kStubBoardUuid.data(), kStubBoardUuid.size());
    return header;
}

static header_api::FlashLayoutHeader build_flash_layout_header(
    const boot_api::BootloaderFlashLayout& layout) noexcept {
    return header_api::FlashLayoutHeader{
        header_api::make_header_prefix(
            header_api::BootloaderHeaderKind::FlashLayout,
            1u,
            sizeof(header_api::FlashLayoutHeader),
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

static header_api::VectorRelocationHeader build_vector_header(
    const boot_api::BootloaderFlashLayout& layout) noexcept {
    return header_api::VectorRelocationHeader{
        header_api::make_header_prefix(
            header_api::BootloaderHeaderKind::VectorRelocation,
            1u,
            sizeof(header_api::VectorRelocationHeader),
            0u),
        layout.appa_base + layout.vtor_app_offset,
        layout.appa_base + 0x100u,
        256u,
        layout.vtor_app_offset,
        static_cast<std::uint32_t>(header_api::VectorRelocationPolicyId::RelocateViaVtor),
        header_api::kVectorRelocationSymbolIsrVectorAlias |
            header_api::kVectorRelocationSymbolResetHandler |
            header_api::kVectorRelocationSymbolFlashOrigin,
    };
}

static header_api::ParameterStorageHeader build_parameter_storage_header(
    const boot_api::BootloaderFlashLayout& layout) noexcept {
    return header_api::ParameterStorageHeader{
        header_api::make_header_prefix(
            header_api::BootloaderHeaderKind::ParameterStorage,
            1u,
            sizeof(header_api::ParameterStorageHeader),
            0u),
        layout.cfg_base,
        layout.cfg_bytes,
        layout.page_bytes,
        16u,
        header_api::kParameterStorageFormatRevisionV1,
        header_api::kParameterStorageFlagPersistent |
            header_api::kParameterStorageFlagProjectOwned |
            header_api::kParameterStorageFlagRecordCrc,
    };
}

static header_api::ProtocolCapabilityHeader build_protocol_capability_header() noexcept {
    return header_api::ProtocolCapabilityHeader{
        header_api::make_header_prefix(
            header_api::BootloaderHeaderKind::ProtocolCapability,
            1u,
            sizeof(header_api::ProtocolCapabilityHeader),
            0u),
        0x00000003u,
        0x00000007u,
        0x00000005u,
        1u,
        512u,
        1000u,
    };
}

static header_api::UpdateStateHeader build_update_state_header(
    const boot_api::BootloaderState& state) noexcept {
    return header_api::UpdateStateHeader{
        header_api::make_header_prefix(
            header_api::BootloaderHeaderKind::UpdateState,
            1u,
            sizeof(header_api::UpdateStateHeader),
            0u),
        state.pending ? 1u : 0u,
        state.active_slot,
        state.pending ? static_cast<std::uint32_t>(boot_api::BootloaderSlot::AppB) : state.active_slot,
        (static_cast<std::uint32_t>(state.health_a) << 0u) |
            (static_cast<std::uint32_t>(state.health_b) << 8u),
        0u,
        state.active_slot == static_cast<std::uint8_t>(boot_api::BootloaderSlot::AppA)
            ? state.run_count_a
            : state.run_count_b,
        state.run_count_a + state.run_count_b,
        0u,
    };
}

static std::uint32_t exported_header_family_bytes() noexcept {
    return sizeof(header_api::ImageHeader) +
        sizeof(header_api::SignatureHeader) +
        sizeof(header_api::ImageSecurityPayloadV1) +
        sizeof(header_api::BoardIdentityHeader) +
        sizeof(header_api::BoardAuthorityPayloadV1) +
        sizeof(header_api::FlashLayoutHeader) +
        sizeof(header_api::VectorRelocationHeader) +
        sizeof(header_api::ParameterStorageHeader) +
        sizeof(header_api::ProtocolCapabilityHeader) +
        sizeof(header_api::UpdateStateHeader);
}

} // namespace

extern "C" {

void inf_esc_core_bootloader_api_rev_1() noexcept {
}

void inf_esc_core_bootloader_get_state(boot_api::BootloaderState* out) noexcept {
    if (!out) {
        return;
    }
    if (!g_loaded) {
        bootloader_stub_init();
    }
    *out = g_state;
}

void inf_esc_core_bootloader_set_state(const boot_api::BootloaderState* st) noexcept {
    if (!st) {
        return;
    }
    g_state = *st;
    g_loaded = true;
}

std::uint8_t inf_esc_core_bootloader_active_slot() noexcept {
    if (!g_loaded) {
        bootloader_stub_init();
    }
    return g_state.active_slot;
}

void inf_esc_core_bootloader_mark_ok() noexcept {
    if (!g_loaded) {
        bootloader_stub_init();
    }

    if (g_state.active_slot == static_cast<std::uint8_t>(boot_api::BootloaderSlot::AppA)) {
        g_state.health_a = 1;
        ++g_state.run_count_a;
    } else {
        g_state.health_b = 1;
        ++g_state.run_count_b;
    }

    g_state.pending = 0;
}

void inf_esc_core_bootloader_mark_fail() noexcept {
    if (!g_loaded) {
        bootloader_stub_init();
    }

    if (g_state.active_slot == static_cast<std::uint8_t>(boot_api::BootloaderSlot::AppA)) {
        g_state.health_a = 0;
        g_state.active_slot = static_cast<std::uint8_t>(boot_api::BootloaderSlot::AppB);
    } else {
        g_state.health_b = 0;
        g_state.active_slot = static_cast<std::uint8_t>(boot_api::BootloaderSlot::AppA);
    }

    g_state.pending = 1;
}

void inf_esc_core_bootloader_get_flash_layout(boot_api::BootloaderFlashLayout* out) noexcept {
    if (!out) {
        return;
    }
    *out = default_flash_layout();
}

std::uint32_t inf_esc_core_bootloader_export_header_family(std::uint8_t* out_bytes,
                                                           std::uint32_t capacity_bytes) noexcept {
    if (!g_loaded) {
        bootloader_stub_init();
    }

    const auto required_bytes = exported_header_family_bytes();
    if (!out_bytes || capacity_bytes < required_bytes) {
        return required_bytes;
    }

    const auto layout = default_flash_layout();
    const auto signature_payload = build_signature_payload();
    const auto board_authority_payload = build_board_authority_payload();
    auto* cursor = out_bytes;
    append_header(cursor, build_image_header(layout));
    append_header(cursor, build_signature_header(layout, signature_payload));
    append_payload(cursor, signature_payload);
    append_header(cursor, build_board_identity_header(board_authority_payload));
    append_payload(cursor, board_authority_payload);
    append_header(cursor, build_flash_layout_header(layout));
    append_header(cursor, build_vector_header(layout));
    append_header(cursor, build_parameter_storage_header(layout));
    append_header(cursor, build_protocol_capability_header());
    append_header(cursor, build_update_state_header(g_state));
    return required_bytes;
}

} // extern "C"
