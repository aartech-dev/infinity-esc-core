/**
 * @file bootloader_stub.cpp
 * @brief Bootloader stub implementation TU (Core, host / bring-up).
 *
 * Selected by CMake when INF_ESC_CORE_BOOTLOADER_BACKEND=stub. Provides
 * the unified bootloader C symbols defined in api_bootloader.hpp by
 * delegating to the canonical baseline FSM helpers in
 * api_bootloader_baseline_state.hpp and the canonical header-family
 * builders in api_bootloader_payload_builders.hpp. Stub-specific
 * concerns (flash layout addresses, demo board UUID, demo verification
 * flags) stay local to this TU; everything else is shared infra.
 *
 * Concurrency: state operations are called from boot setup or update
 * orchestration, never on the inner-loop hot path.
 *
 * [placeholder-version: bootloader_stub.cpp v3]
 */

#include <inf_esc_core/bootloader/api/api_bootloader.hpp>
#include <inf_esc_core/bootloader/api/api_bootloader_baseline_state.hpp>
#include <inf_esc_core/bootloader/api/api_bootloader_headers.hpp>
#include <inf_esc_core/bootloader/api/api_bootloader_payload_builders.hpp>

#include <cstring>

namespace boot_api = inf_esc_core::bootloader::api;
namespace header_api = inf_esc_core::bootloader::api;

namespace {

// Demo board UUID for the host stub. A real board backend would source
// this from secure storage / OTP; we bake a recognisable byte pattern
// here so validators can confirm the round-trip.
constexpr std::uint8_t kStubBoardUuid[16] = {
    0x00u, 0x11u, 0x22u, 0x33u, 0x44u, 0x55u, 0x66u, 0x77u,
    0x88u, 0x99u, 0xaau, 0xbbu, 0xccu, 0xddu, 0xeeu, 0xffu,
};

// Stub demo flash layout. Real boards override this through their own
// backend TU; the addresses below are typical Cortex-M values that let
// host validation tools chew through the header stream.
constexpr boot_api::BootloaderFlashLayout kStubFlashLayout{
    0x08000000u, // flash_base
    0x00040000u, // flash_bytes
    0x00000800u, // page_bytes
    0x08000000u, // bl_base
    0x00002000u, // bl_bytes
    0x08002000u, // appa_base
    0x0001E000u, // appa_bytes
    0x0803E000u, // cfg_base
    0x00002000u, // cfg_bytes
    0u,          // vtor_app_offset
};

static boot_api::BootloaderState g_state{};
static bool g_loaded = false;

inline void ensure_loaded() noexcept {
    if (g_loaded) {
        return;
    }
    boot_api::baseline_init_state(g_state);
    g_loaded = true;
}

// Demo security payload. The image_hash field is filled with a
// recognisable byte pattern; a real signer would write the actual
// SHA-256 of the image.
//
// Task #17 — kVerificationFlagSignatureVerified and
// kVerificationFlagOwnerAuthorityRequired are deliberately NOT set:
// ECDSA/SHA-256 image verification and the owner-authority
// challenge-response are not implemented in the stub or the Engine
// bootloaders today. Setting the bits without enforcement would be a
// drone-safety lie. The stub still claims "signature present" (the
// metadata slot exists) and "board UUID bound" (binding policy is
// enforced).
inline boot_api::ImageSecurityPayloadV1 stub_security_payload() noexcept {
    auto payload = boot_api::make_anonymous_image_security_payload();
    payload.verification_flags =
        header_api::kVerificationFlagSignaturePresent |
        header_api::kVerificationFlagBoardUuidBound;
    payload.binding_policy =
        static_cast<std::uint32_t>(header_api::BootloaderBindingPolicy::SingleBoardUuid);
    payload.issuer_identity = 0x01u;
    payload.owner_authority_kind = header_api::kAuthorityKindNone;
    payload.inspection_authority_kind = header_api::kAuthorityKindInspectionReader;
    std::memset(payload.image_hash, 0x5a, sizeof(payload.image_hash));
    return payload;
}

// Demo board-authority payload bound to kStubBoardUuid.
inline boot_api::BoardAuthorityPayloadV1 stub_board_authority_payload() noexcept {
    auto payload = boot_api::make_anonymous_board_authority_payload(1u, 1u);
    payload.binding_policy =
        static_cast<std::uint32_t>(header_api::BootloaderBindingPolicy::SingleBoardUuid);
    payload.authority_flags = 0u;
    std::memcpy(payload.board_uuid, kStubBoardUuid, sizeof(payload.board_uuid));
    std::memcpy(payload.owner_authority_uuid, kStubBoardUuid, sizeof(payload.owner_authority_uuid));
    std::memcpy(payload.inspection_authority_uuid, kStubBoardUuid, sizeof(payload.inspection_authority_uuid));
    return payload;
}

inline boot_api::ExportedHeaderFamilyInputs stub_export_inputs() noexcept {
    boot_api::ExportedHeaderFamilyInputs in{};
    in.layout = kStubFlashLayout;
    in.state = g_state;
    in.board_family_id = 1u;
    in.board_variant_id = 1u;
    in.hardware_revision = 1u;
    in.board_compatibility_flags = 0u;
    std::memcpy(in.board_uuid, kStubBoardUuid, sizeof(in.board_uuid));

    in.image_id = 1u;
    in.image_version = 1u;
    in.signature_kind = 1u;
    in.signature_key_id = 99u;

    in.vector_alignment_bytes = 256u;
    in.vector_policy_id = static_cast<std::uint32_t>(header_api::VectorRelocationPolicyId::RelocateViaVtor);
    in.vector_symbol_mask =
        header_api::kVectorRelocationSymbolIsrVectorAlias |
        header_api::kVectorRelocationSymbolResetHandler |
        header_api::kVectorRelocationSymbolFlashOrigin;

    in.parameter_storage_base = kStubFlashLayout.cfg_base;
    in.parameter_storage_bytes = kStubFlashLayout.cfg_bytes;
    in.parameter_erase_block_bytes = kStubFlashLayout.page_bytes;
    in.parameter_record_bytes = 16u;
    in.parameter_format_revision = header_api::kParameterStorageFormatRevisionV1;
    in.parameter_storage_flags =
        header_api::kParameterStorageFlagPersistent |
        header_api::kParameterStorageFlagProjectOwned |
        header_api::kParameterStorageFlagRecordCrc;

    in.protocol_transport_mask = 0x00000003u;
    in.protocol_command_mask = 0x00000007u;
    in.protocol_capability_flags = 0x00000005u;
    in.protocol_revision = 1u;
    in.protocol_max_transfer_bytes = 512u;
    in.protocol_timeout_ms = 1000u;

    in.pending_slot = static_cast<std::uint32_t>(g_state.active_slot);
    in.failure_count = 0u;
    in.monotonic_counter = g_state.run_count_a;
    in.last_error_code = 0u;

    in.image_security_payload = stub_security_payload();
    in.board_authority_payload = stub_board_authority_payload();
    return in;
}

} // namespace

extern "C" {

void inf_esc_core_bootloader_api_rev_1() noexcept {}

void inf_esc_core_bootloader_get_state(boot_api::BootloaderState* out) noexcept {
    ensure_loaded();
    boot_api::baseline_get_state(g_state, out);
}

void inf_esc_core_bootloader_set_state(const boot_api::BootloaderState* st) noexcept {
    boot_api::baseline_set_state(g_state, st);
    if (st) {
        g_loaded = true;
    }
}

std::uint8_t inf_esc_core_bootloader_active_slot() noexcept {
    ensure_loaded();
    return boot_api::baseline_active_slot(g_state);
}

void inf_esc_core_bootloader_mark_ok() noexcept {
    ensure_loaded();
    boot_api::baseline_mark_ok(g_state);
}

void inf_esc_core_bootloader_mark_fail() noexcept {
    ensure_loaded();
    boot_api::baseline_mark_fail(g_state);
}

void inf_esc_core_bootloader_get_flash_layout(boot_api::BootloaderFlashLayout* out) noexcept {
    if (!out) {
        return;
    }
    *out = kStubFlashLayout;
}

std::uint32_t inf_esc_core_bootloader_export_header_family(std::uint8_t* out_bytes,
                                                           std::uint32_t capacity_bytes) noexcept {
    ensure_loaded();
    const auto inputs = stub_export_inputs();
    return boot_api::export_header_family(inputs, out_bytes, capacity_bytes);
}

} // extern "C"
