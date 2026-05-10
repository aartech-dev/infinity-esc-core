#pragma once
/**
 * @file api_bootloader_headers.hpp
 * @brief Stable bootloader header family contract for Core, board repos
 *        and downstream validation tools.
 *
 * Each concrete header starts with BootloaderHeaderPrefix. Field offsets
 * are intentionally fixed so validators, tools and firmware can parse
 * the family without board-specific knowledge. Wire layout is locked by
 * the static_asserts at the bottom of the file; any field reorder is an
 * ABI break.
 *
 * Concurrency: header_family_descriptor() is called from validation /
 * boot setup paths, never on the inner-loop hot path.
 *
 * [placeholder-version: api_bootloader_headers.hpp v2]
 */

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace inf_esc_core::bootloader::api {

enum class BootloaderHeaderKind : std::uint16_t {
    Image = 1,
    Signature = 2,
    BoardIdentity = 3,
    FlashLayout = 4,
    VectorRelocation = 5,
    ParameterStorage = 6,
    ProtocolCapability = 7,
    UpdateState = 8
};

enum class VectorRelocationPolicyId : std::uint32_t {
    FixedAtImageBase = 1,
    RelocateViaVtor = 2
};

enum class ParameterStorageKind : std::uint32_t {
    None = 0,
    RamMirror = 1,
    FlashPageMirror = 2
};

enum class BootloaderBindingPolicy : std::uint32_t {
    Unrestricted = 0,
    BoardFamily = 1,
    BoardVariant = 2,
    SingleBoardUuid = 3,
    BoardUuidSet = 4
};

constexpr std::uint32_t kBootloaderHeaderFamilyMagic = 0x49454248u; // "IEBH"
constexpr std::uint32_t kBootloaderHeaderFamilyRevision = 1u;
constexpr std::uint32_t kImageChecksumKindCrc32 = 1u;
constexpr std::uint32_t kImageHashKindSha256 = 1u;
constexpr std::uint32_t kVerificationFlagSignaturePresent = 1u << 0;
constexpr std::uint32_t kVerificationFlagSignatureVerified = 1u << 1;
constexpr std::uint32_t kVerificationFlagBoardUuidBound = 1u << 2;
constexpr std::uint32_t kVerificationFlagCompetitionLock = 1u << 3;
constexpr std::uint32_t kVerificationFlagHandoutLock = 1u << 4;
constexpr std::uint32_t kVerificationFlagOwnerAuthorityRequired = 1u << 5;
constexpr std::uint32_t kVerificationFlagInspectionAuthorityRequired = 1u << 6;
constexpr std::uint32_t kVerificationFlagSecurityReviewRequired = 1u << 7;
constexpr std::uint32_t kVectorRelocationSymbolIsrVectorAlias = 1u << 0;
constexpr std::uint32_t kVectorRelocationSymbolResetHandler = 1u << 1;
constexpr std::uint32_t kVectorRelocationSymbolFlashOrigin = 1u << 2;
constexpr std::uint32_t kParameterStorageFlagVolatileMirror = 1u << 0;
constexpr std::uint32_t kParameterStorageFlagPersistent = 1u << 1;
constexpr std::uint32_t kParameterStorageFlagAppendOnlyRecords = 1u << 2;
constexpr std::uint32_t kParameterStorageFlagProjectOwned = 1u << 3;
constexpr std::uint32_t kParameterStorageFlagRecordCrc = 1u << 4;
constexpr std::uint32_t kParameterStorageFormatRevisionV1 = 1u;
constexpr std::uint32_t kAuthorityKindNone = 0u;
constexpr std::uint32_t kAuthorityKindOwnerReader = 1u;
constexpr std::uint32_t kAuthorityKindInspectionReader = 2u;
constexpr std::uint32_t kAuthorityKindOwnerWriter = 3u;
constexpr std::uint32_t kIdentitySecurityContractRevisionV1 = 1u;

struct BootloaderHeaderFamilyDescriptor {
    std::uint32_t family_magic;
    std::uint32_t family_revision;
    std::uint32_t prefix_bytes;
    std::uint32_t supported_header_mask;
    std::uint32_t max_header_bytes;
};

struct BootloaderHeaderPrefix {
    std::uint32_t family_magic;
    std::uint16_t header_kind;
    std::uint16_t header_revision;
    std::uint32_t header_bytes;
    std::uint32_t payload_bytes;
    std::uint32_t flags;
    std::uint32_t crc32;
};

struct ImageHeader {
    BootloaderHeaderPrefix prefix;
    std::uint32_t image_id;
    std::uint32_t image_base;
    std::uint32_t image_bytes;
    std::uint32_t vector_base;
    std::uint32_t entry_point;
    std::uint32_t image_crc32;
    std::uint32_t image_version;
};

struct SignatureHeader {
    BootloaderHeaderPrefix prefix;
    std::uint32_t signature_kind;
    std::uint32_t key_id;
    std::uint32_t signed_region_base;
    std::uint32_t signed_region_bytes;
    std::uint32_t signature_offset;
    std::uint32_t signature_bytes;
    std::uint32_t verification_flags;
};

// TODO(opt-in-identity): The board_uuid field is the canonical per-unit
// identifier across both lanes. Private requires a non-zero UUID and rejects
// updates without one. Public is opt-in: the lane defaults to all-zero and
// only emits a real UUID when the board build passes
// INF_ESC_PUBLIC_REMORA_OPT_IN_IDENTITY=ON. ABI of this struct must NOT
// change; the opt-in switch only flips between zero-fill and populated bytes.
struct BoardIdentityHeader {
    BootloaderHeaderPrefix prefix;
    std::uint32_t board_family_id;
    std::uint32_t board_variant_id;
    std::uint32_t hardware_revision;
    std::uint32_t compatibility_flags;
    std::uint8_t board_uuid[16];
};

struct FlashLayoutHeader {
    BootloaderHeaderPrefix prefix;
    std::uint32_t flash_base;
    std::uint32_t flash_bytes;
    std::uint32_t page_bytes;
    std::uint32_t boot_base;
    std::uint32_t boot_bytes;
    std::uint32_t app_base;
    std::uint32_t app_bytes;
    std::uint32_t parameter_base;
    std::uint32_t parameter_bytes;
    std::uint32_t vtor_app_offset;
};

struct VectorRelocationHeader {
    BootloaderHeaderPrefix prefix;
    std::uint32_t vector_base;
    std::uint32_t entry_point;
    std::uint32_t vector_alignment_bytes;
    std::uint32_t relocation_offset;
    std::uint32_t policy_id;
    std::uint32_t symbol_mask;
};

struct ParameterStorageHeader {
    BootloaderHeaderPrefix prefix;
    std::uint32_t storage_base;
    std::uint32_t storage_bytes;
    std::uint32_t erase_block_bytes;
    std::uint32_t record_bytes;
    std::uint32_t format_revision;
    std::uint32_t storage_flags;
};

struct ProtocolCapabilityHeader {
    BootloaderHeaderPrefix prefix;
    std::uint32_t transport_mask;
    std::uint32_t command_mask;
    std::uint32_t capability_flags;
    std::uint32_t protocol_revision;
    std::uint32_t max_transfer_bytes;
    std::uint32_t timeout_ms;
};

struct UpdateStateHeader {
    BootloaderHeaderPrefix prefix;
    std::uint32_t state_flags;
    std::uint32_t active_slot;
    std::uint32_t pending_slot;
    std::uint32_t health_flags;
    std::uint32_t failure_count;
    std::uint32_t ok_count;
    std::uint32_t monotonic_counter;
    std::uint32_t last_error_code;
};

struct ImageSecurityPayloadV1 {
    std::uint32_t contract_revision;
    std::uint32_t checksum_kind;
    std::uint32_t hash_kind;
    std::uint32_t verification_flags;
    std::uint32_t binding_policy;
    std::uint32_t issuer_identity;
    std::uint32_t owner_authority_kind;
    std::uint32_t inspection_authority_kind;
    std::uint8_t image_hash[32];
};

struct BoardAuthorityPayloadV1 {
    std::uint32_t contract_revision;
    std::uint32_t board_family_id;
    std::uint32_t board_variant_id;
    std::uint32_t binding_policy;
    std::uint32_t authority_flags;
    std::uint8_t board_uuid[16];
    std::uint8_t owner_authority_uuid[16];
    std::uint8_t inspection_authority_uuid[16];
};

constexpr std::uint32_t header_kind_bit(BootloaderHeaderKind kind) noexcept {
    return 1u << (static_cast<std::uint32_t>(kind) - 1u);
}

constexpr std::uint32_t kBootloaderSupportedHeaderMaskV1 =
    header_kind_bit(BootloaderHeaderKind::Image) |
    header_kind_bit(BootloaderHeaderKind::Signature) |
    header_kind_bit(BootloaderHeaderKind::BoardIdentity) |
    header_kind_bit(BootloaderHeaderKind::FlashLayout) |
    header_kind_bit(BootloaderHeaderKind::VectorRelocation) |
    header_kind_bit(BootloaderHeaderKind::ParameterStorage) |
    header_kind_bit(BootloaderHeaderKind::ProtocolCapability) |
    header_kind_bit(BootloaderHeaderKind::UpdateState);

constexpr std::uint32_t max_u32(std::uint32_t a, std::uint32_t b) noexcept {
    return a > b ? a : b;
}

constexpr std::uint32_t kBootloaderHeaderFamilyMaxBytes =
    max_u32(
        static_cast<std::uint32_t>(sizeof(SignatureHeader) + sizeof(ImageSecurityPayloadV1)),
        max_u32(
            static_cast<std::uint32_t>(sizeof(BoardIdentityHeader) + sizeof(BoardAuthorityPayloadV1)),
            static_cast<std::uint32_t>(sizeof(FlashLayoutHeader))));

constexpr BootloaderHeaderFamilyDescriptor kBootloaderHeaderFamilyV1{
    kBootloaderHeaderFamilyMagic,
    kBootloaderHeaderFamilyRevision,
    sizeof(BootloaderHeaderPrefix),
    kBootloaderSupportedHeaderMaskV1,
    kBootloaderHeaderFamilyMaxBytes
};

constexpr BootloaderHeaderPrefix make_header_prefix(BootloaderHeaderKind kind,
                                                    std::uint16_t header_revision,
                                                    std::uint32_t header_bytes,
                                                    std::uint32_t payload_bytes,
                                                    std::uint32_t flags = 0u) noexcept {
    return BootloaderHeaderPrefix{
        kBootloaderHeaderFamilyMagic,
        static_cast<std::uint16_t>(kind),
        header_revision,
        header_bytes,
        payload_bytes,
        flags,
        0u
    };
}

namespace detail {

extern "C" {

void inf_esc_core_bootloader_header_family_api_rev_1() noexcept;
void inf_esc_core_bootloader_get_header_family_descriptor(BootloaderHeaderFamilyDescriptor* out) noexcept;

} // extern "C"

} // namespace detail

inline BootloaderHeaderFamilyDescriptor header_family_descriptor() noexcept {
    // Linker-pinned revision gate: direct call replaces the older
    // volatile-pointer trick and survives LTO/DCE. A missing or
    // mismatched header-family backend fails to link instead of
    // producing UB at runtime.
    detail::inf_esc_core_bootloader_header_family_api_rev_1();

    BootloaderHeaderFamilyDescriptor out{};
    detail::inf_esc_core_bootloader_get_header_family_descriptor(&out);
    return out;
}

static_assert(std::is_standard_layout_v<BootloaderHeaderPrefix>, "Header prefix must stay standard layout.");
static_assert(sizeof(BootloaderHeaderPrefix) == 24u, "Header prefix size changed.");
static_assert(offsetof(BootloaderHeaderPrefix, crc32) == 20u, "Header prefix offsets changed.");
static_assert(offsetof(ImageHeader, image_base) == 28u, "ImageHeader image_base offset changed.");
static_assert(offsetof(SignatureHeader, signature_offset) == 40u, "SignatureHeader signature_offset offset changed.");
static_assert(offsetof(BoardIdentityHeader, board_uuid) == 40u, "BoardIdentityHeader UUID offset changed.");
static_assert(offsetof(FlashLayoutHeader, page_bytes) == 32u, "FlashLayoutHeader page_bytes offset changed.");
static_assert(offsetof(VectorRelocationHeader, relocation_offset) == 36u, "VectorRelocationHeader relocation_offset offset changed.");
static_assert(offsetof(ParameterStorageHeader, format_revision) == 40u, "ParameterStorageHeader format_revision offset changed.");
static_assert(offsetof(ProtocolCapabilityHeader, protocol_revision) == 36u, "ProtocolCapabilityHeader protocol_revision offset changed.");
static_assert(offsetof(UpdateStateHeader, monotonic_counter) == 48u, "UpdateStateHeader monotonic_counter offset changed.");
static_assert(sizeof(ImageSecurityPayloadV1) == 64u, "ImageSecurityPayloadV1 layout changed.");
static_assert(offsetof(ImageSecurityPayloadV1, image_hash) == 32u, "ImageSecurityPayloadV1 image_hash offset changed.");
static_assert(sizeof(BoardAuthorityPayloadV1) == 68u, "BoardAuthorityPayloadV1 layout changed.");
static_assert(offsetof(BoardAuthorityPayloadV1, board_uuid) == 20u, "BoardAuthorityPayloadV1 board_uuid offset changed.");

} // namespace inf_esc_core::bootloader::api
