/**
 * @file test_bootloader_contract_unit.cpp
 * @brief Unit tests for the bootloader ABI contract + baseline helpers
 *        (Core).
 *
 * Self-contained header-driven tests: exercises the inline baseline FSM
 * helpers in api_bootloader_baseline_state.hpp, the header-family
 * builders in api_bootloader_payload_builders.hpp, and the static
 * size / offset asserts in api_bootloader_headers.hpp.
 *
 * Does NOT call the inf_esc_core_bootloader_* extern "C" symbols
 * because those depend on the chosen backend (stub vs board) — link to
 * any of those is exercised by the smoke test suite where appropriate.
 *
 * [placeholder-version: test_bootloader_contract_unit.cpp v1]
 */

#include <inf_esc_core/bootloader/api/api_bootloader.hpp>
#include <inf_esc_core/bootloader/api/api_bootloader_baseline_state.hpp>
#include <inf_esc_core/bootloader/api/api_bootloader_headers.hpp>
#include <inf_esc_core/bootloader/api/api_bootloader_payload_builders.hpp>
#include <support/inf_test_runner.hpp>

namespace bootloader_api = inf_esc_core::bootloader::api;

namespace {

void abi_layout_is_locked() {
    INF_TEST_CASE("abi_layout_is_locked");
    INF_TEST_REQUIRE_EQ(sizeof(bootloader_api::BootloaderState), 16u);
    INF_TEST_REQUIRE_EQ(alignof(bootloader_api::BootloaderState), 4u);
    INF_TEST_REQUIRE_EQ(sizeof(bootloader_api::BootloaderFlashLayout), 40u);
    INF_TEST_REQUIRE_EQ(alignof(bootloader_api::BootloaderFlashLayout), 4u);

    // Header family layout — these duplicate the static_asserts in the
    // header so a runtime regression also surfaces a clear test failure.
    INF_TEST_REQUIRE_EQ(sizeof(bootloader_api::BootloaderHeaderPrefix), 24u);
    INF_TEST_REQUIRE_EQ(sizeof(bootloader_api::ImageSecurityPayloadV1), 64u);
    INF_TEST_REQUIRE_EQ(sizeof(bootloader_api::BoardAuthorityPayloadV1), 68u);
}

void single_slot_enum_pinned() {
    INF_TEST_CASE("single_slot_enum_pinned");
    INF_TEST_REQUIRE_EQ(static_cast<unsigned>(bootloader_api::BootloaderSlot::AppA), 0u);
}

void state_magic_constant_pinned() {
    INF_TEST_CASE("state_magic_constant_pinned");
    INF_TEST_REQUIRE_EQ(bootloader_api::kBootloaderStateMagicV1, 0x42535431u);
}

void baseline_init_state_sets_canonical_defaults() {
    INF_TEST_CASE("baseline_init_state_sets_canonical_defaults");
    bootloader_api::BootloaderState s{};
    s.magic = 0xDEADBEEFu;
    s.active_slot = 99u;
    s.pending = 7u;
    s.health_a = 0u;
    s.run_count_a = 12345u;

    bootloader_api::baseline_init_state(s);

    INF_TEST_REQUIRE_EQ(s.magic, bootloader_api::kBootloaderStateMagicV1);
    INF_TEST_REQUIRE_EQ(static_cast<unsigned>(s.active_slot),
                        static_cast<unsigned>(bootloader_api::BootloaderSlot::AppA));
    INF_TEST_REQUIRE_EQ(s.pending, 0u);
    INF_TEST_REQUIRE_EQ(s.health_a, 1u);
    INF_TEST_REQUIRE_EQ(s.reserved0, 0u);
    INF_TEST_REQUIRE_EQ(s.run_count_a, 0u);
    INF_TEST_REQUIRE_EQ(s.crc, 0u);
}

void baseline_mark_ok_increments_run_count_and_clears_pending() {
    INF_TEST_CASE("baseline_mark_ok_increments_run_count_and_clears_pending");
    bootloader_api::BootloaderState s{};
    bootloader_api::baseline_init_state(s);
    s.pending = 1u;
    s.health_a = 0u;
    s.run_count_a = 5u;

    bootloader_api::baseline_mark_ok(s);
    INF_TEST_REQUIRE_EQ(s.health_a, 1u);
    INF_TEST_REQUIRE_EQ(s.pending, 0u);
    INF_TEST_REQUIRE_EQ(s.run_count_a, 6u);

    // Saturation guard: run_count_a stops incrementing at 0xFFFFFFFF.
    s.run_count_a = 0xFFFFFFFFu;
    bootloader_api::baseline_mark_ok(s);
    INF_TEST_REQUIRE_EQ(s.run_count_a, 0xFFFFFFFFu);
}

void baseline_mark_fail_clears_health_and_pending() {
    INF_TEST_CASE("baseline_mark_fail_clears_health_and_pending");
    bootloader_api::BootloaderState s{};
    bootloader_api::baseline_init_state(s);
    s.pending = 1u;
    s.health_a = 1u;

    bootloader_api::baseline_mark_fail(s);
    INF_TEST_REQUIRE_EQ(s.health_a, 0u);
    INF_TEST_REQUIRE_EQ(s.pending, 0u);
}

void baseline_get_set_round_trip() {
    INF_TEST_CASE("baseline_get_set_round_trip");
    bootloader_api::BootloaderState src{};
    bootloader_api::baseline_init_state(src);
    src.run_count_a = 0xABCDu;
    src.crc = 0x12345678u;

    bootloader_api::BootloaderState dst{};
    bootloader_api::baseline_get_state(src, &dst);
    INF_TEST_REQUIRE_EQ(dst.run_count_a, 0xABCDu);
    INF_TEST_REQUIRE_EQ(dst.crc, 0x12345678u);

    bootloader_api::BootloaderState updated{};
    bootloader_api::baseline_set_state(updated, &src);
    INF_TEST_REQUIRE_EQ(updated.magic, bootloader_api::kBootloaderStateMagicV1);
    INF_TEST_REQUIRE_EQ(updated.crc, 0x12345678u);

    // Null-pointer paths must be safe no-ops.
    bootloader_api::baseline_get_state(src, nullptr);
    bootloader_api::baseline_set_state(updated, nullptr);
    INF_TEST_REQUIRE_EQ(updated.crc, 0x12345678u);
}

void baseline_fill_flash_layout_maps_inputs() {
    INF_TEST_CASE("baseline_fill_flash_layout_maps_inputs");
    bootloader_api::BaselineFlashLayoutInputs in{};
    in.flash_base = 0x08000000u;
    in.flash_bytes = 0x00040000u;
    in.page_bytes = 0x00000800u;
    in.boot_base = 0x08000000u;
    in.boot_bytes = 0x00002000u;
    in.app_base = 0x08002000u;
    in.app_bytes = 0x0001E000u;
    in.cfg_base = 0x0803E000u;
    in.cfg_bytes = 0x00002000u;
    in.vtor_app_offset = 0x100u;

    bootloader_api::BootloaderFlashLayout out{};
    bootloader_api::baseline_fill_flash_layout(in, &out);

    INF_TEST_REQUIRE_EQ(out.flash_base, in.flash_base);
    INF_TEST_REQUIRE_EQ(out.bl_base, in.boot_base);
    INF_TEST_REQUIRE_EQ(out.bl_bytes, in.boot_bytes);
    INF_TEST_REQUIRE_EQ(out.appa_base, in.app_base);
    INF_TEST_REQUIRE_EQ(out.appa_bytes, in.app_bytes);
    INF_TEST_REQUIRE_EQ(out.cfg_base, in.cfg_base);
    INF_TEST_REQUIRE_EQ(out.vtor_app_offset, in.vtor_app_offset);

    // Null pointer is a safe no-op.
    bootloader_api::baseline_fill_flash_layout(in, nullptr);
}

void header_kind_bits_pinned() {
    INF_TEST_CASE("header_kind_bits_pinned");
    INF_TEST_REQUIRE_EQ(bootloader_api::header_kind_bit(bootloader_api::BootloaderHeaderKind::Image), 1u << 0);
    INF_TEST_REQUIRE_EQ(bootloader_api::header_kind_bit(bootloader_api::BootloaderHeaderKind::UpdateState), 1u << 7);
    INF_TEST_REQUIRE_EQ(bootloader_api::kBootloaderSupportedHeaderMaskV1, 0xFFu);
}

void make_header_prefix_stamps_family_magic() {
    INF_TEST_CASE("make_header_prefix_stamps_family_magic");
    const auto prefix = bootloader_api::make_header_prefix(
        bootloader_api::BootloaderHeaderKind::Image, 1u, 32u, 8u, 0xCAFEu);
    INF_TEST_REQUIRE_EQ(prefix.family_magic, bootloader_api::kBootloaderHeaderFamilyMagic);
    INF_TEST_REQUIRE_EQ(prefix.header_kind, static_cast<unsigned>(bootloader_api::BootloaderHeaderKind::Image));
    INF_TEST_REQUIRE_EQ(prefix.header_revision, 1u);
    INF_TEST_REQUIRE_EQ(prefix.header_bytes, 32u);
    INF_TEST_REQUIRE_EQ(prefix.payload_bytes, 8u);
    INF_TEST_REQUIRE_EQ(prefix.flags, 0xCAFEu);
    INF_TEST_REQUIRE_EQ(prefix.crc32, 0u);
}

void exported_header_family_byte_budget_is_stable() {
    INF_TEST_CASE("exported_header_family_byte_budget_is_stable");
    // Sum of the canonical 10-record stream from payload_builders.hpp.
    const std::uint32_t expected =
        sizeof(bootloader_api::ImageHeader) +
        sizeof(bootloader_api::SignatureHeader) +
        sizeof(bootloader_api::ImageSecurityPayloadV1) +
        sizeof(bootloader_api::BoardIdentityHeader) +
        sizeof(bootloader_api::BoardAuthorityPayloadV1) +
        sizeof(bootloader_api::FlashLayoutHeader) +
        sizeof(bootloader_api::VectorRelocationHeader) +
        sizeof(bootloader_api::ParameterStorageHeader) +
        sizeof(bootloader_api::ProtocolCapabilityHeader) +
        sizeof(bootloader_api::UpdateStateHeader);
    INF_TEST_REQUIRE_EQ(bootloader_api::exported_header_family_bytes(), expected);
}

void anonymous_security_payload_is_well_formed() {
    INF_TEST_CASE("anonymous_security_payload_is_well_formed");
    const auto payload = bootloader_api::make_anonymous_image_security_payload();
    INF_TEST_REQUIRE_EQ(payload.contract_revision, bootloader_api::kIdentitySecurityContractRevisionV1);
    INF_TEST_REQUIRE_EQ(payload.checksum_kind, bootloader_api::kImageChecksumKindCrc32);
    INF_TEST_REQUIRE_EQ(payload.hash_kind, bootloader_api::kImageHashKindSha256);
    INF_TEST_REQUIRE_EQ(payload.binding_policy,
                        static_cast<unsigned>(bootloader_api::BootloaderBindingPolicy::Unrestricted));
    INF_TEST_REQUIRE_EQ(payload.owner_authority_kind, bootloader_api::kAuthorityKindNone);
    INF_TEST_REQUIRE_EQ(payload.inspection_authority_kind, bootloader_api::kAuthorityKindNone);
}

} // namespace

int main() {
    abi_layout_is_locked();
    single_slot_enum_pinned();
    state_magic_constant_pinned();
    baseline_init_state_sets_canonical_defaults();
    baseline_mark_ok_increments_run_count_and_clears_pending();
    baseline_mark_fail_clears_health_and_pending();
    baseline_get_set_round_trip();
    baseline_fill_flash_layout_maps_inputs();
    header_kind_bits_pinned();
    make_header_prefix_stamps_family_magic();
    exported_header_family_byte_budget_is_stable();
    anonymous_security_payload_is_well_formed();
    INF_TEST_MAIN_RETURN();
}
