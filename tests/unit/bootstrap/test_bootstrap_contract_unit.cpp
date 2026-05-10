/**
 * @file test_bootstrap_contract_unit.cpp
 * @brief Unit tests for the bootstrap ABI contract (Core).
 *
 * Self-contained: links the api_bootstrap.hpp inline wrapper against
 * whichever backend the build selected (the Core stub on host runs).
 * Verifies:
 *  - rev_1 link-pin succeeds (proven by the link itself)
 *  - contract() returns a populated record without crashing
 *  - the static_assert-pinned ABI sizes hold at runtime too
 *  - enum value pinning (BootstrapLane / VectorPolicy / SlotPolicy)
 *  - flag bit positions are stable
 *  - contract_magic / supported_header_mask are non-zero on the stub
 *
 * [placeholder-version: test_bootstrap_contract_unit.cpp v1]
 */

#include <inf_esc_core/bootstrap/api/api_bootstrap.hpp>
#include <inf_esc_core/bootloader/api/api_bootloader_headers.hpp>
#include <support/inf_test_runner.hpp>

namespace bootstrap_api = inf_esc_core::bootstrap::api;
namespace bootloader_api = inf_esc_core::bootloader::api;

namespace {

void abi_layout_is_locked() {
    INF_TEST_CASE("abi_layout_is_locked");
    INF_TEST_REQUIRE_EQ(sizeof(bootstrap_api::BootstrapContract), 76u);
    INF_TEST_REQUIRE_EQ(alignof(bootstrap_api::BootstrapContract), 4u);
}

void enum_values_are_pinned() {
    INF_TEST_CASE("enum_values_are_pinned");
    INF_TEST_REQUIRE_EQ(static_cast<unsigned>(bootstrap_api::BootstrapLane::Unknown), 0u);
    INF_TEST_REQUIRE_EQ(static_cast<unsigned>(bootstrap_api::BootstrapLane::PublicHal), 1u);
    INF_TEST_REQUIRE_EQ(static_cast<unsigned>(bootstrap_api::BootstrapLane::PrivateRegister), 2u);

    INF_TEST_REQUIRE_EQ(static_cast<unsigned>(bootstrap_api::BootstrapVectorPolicy::Unknown), 0u);
    INF_TEST_REQUIRE_EQ(static_cast<unsigned>(bootstrap_api::BootstrapVectorPolicy::FixedAtImageBase), 1u);
    INF_TEST_REQUIRE_EQ(static_cast<unsigned>(bootstrap_api::BootstrapVectorPolicy::RelocateViaVtor), 2u);

    INF_TEST_REQUIRE_EQ(static_cast<unsigned>(bootstrap_api::BootstrapSlotPolicy::Unknown), 0u);
    INF_TEST_REQUIRE_EQ(static_cast<unsigned>(bootstrap_api::BootstrapSlotPolicy::SingleImage), 1u);
    INF_TEST_REQUIRE_EQ(static_cast<unsigned>(bootstrap_api::BootstrapSlotPolicy::SingleSlotLatch), 2u);
}

void flag_bits_are_pinned() {
    INF_TEST_CASE("flag_bits_are_pinned");
    INF_TEST_REQUIRE_EQ(bootstrap_api::kBootstrapFlagBoardBindingRequired, 1u << 0);
    INF_TEST_REQUIRE_EQ(bootstrap_api::kBootstrapFlagOwnsVectorContract, 1u << 1);
    INF_TEST_REQUIRE_EQ(bootstrap_api::kBootstrapFlagSupportsBootloaderHeaders, 1u << 2);
    INF_TEST_REQUIRE_EQ(bootstrap_api::kBootstrapFlagRequiresReleaseValidation, 1u << 3);

    INF_TEST_REQUIRE_EQ(bootstrap_api::kBootstrapSymbolIsrVectorSection, 1u << 0);
    INF_TEST_REQUIRE_EQ(bootstrap_api::kBootstrapSymbolIsrVectorAlias, 1u << 1);
    INF_TEST_REQUIRE_EQ(bootstrap_api::kBootstrapSymbolResetHandler, 1u << 2);
    INF_TEST_REQUIRE_EQ(bootstrap_api::kBootstrapSymbolFlashRegion, 1u << 3);
}

void contract_is_published() {
    INF_TEST_CASE("contract_is_published");
    // contract() also pins the rev_1 symbol via direct call.
    const auto contract = bootstrap_api::contract();

    // Stub backend stamps "IEBC" magic and revision 1.
    INF_TEST_REQUIRE_EQ(contract.contract_magic, 0x49454243u);
    INF_TEST_REQUIRE_EQ(contract.contract_revision, 1u);

    // Stub publishes board-binding-required + vector-contract +
    // bootloader-headers + release-validation flags.
    const std::uint32_t expected_flags =
        bootstrap_api::kBootstrapFlagBoardBindingRequired |
        bootstrap_api::kBootstrapFlagOwnsVectorContract |
        bootstrap_api::kBootstrapFlagSupportsBootloaderHeaders |
        bootstrap_api::kBootstrapFlagRequiresReleaseValidation;
    INF_TEST_REQUIRE_EQ(contract.flags, expected_flags);

    // Stub publishes the full required symbol mask.
    const std::uint32_t expected_symbols =
        bootstrap_api::kBootstrapSymbolIsrVectorSection |
        bootstrap_api::kBootstrapSymbolIsrVectorAlias |
        bootstrap_api::kBootstrapSymbolResetHandler |
        bootstrap_api::kBootstrapSymbolFlashRegion;
    INF_TEST_REQUIRE_EQ(contract.required_symbol_mask, expected_symbols);

    // supported_header_mask references the bootloader header family v1
    // bitmask, regardless of which board lane is bound.
    INF_TEST_REQUIRE_EQ(contract.supported_header_mask,
                        bootloader_api::kBootloaderSupportedHeaderMaskV1);
}

void contract_is_repeatable() {
    INF_TEST_CASE("contract_is_repeatable");
    const auto a = bootstrap_api::contract();
    const auto b = bootstrap_api::contract();
    INF_TEST_REQUIRE_EQ(a.contract_magic, b.contract_magic);
    INF_TEST_REQUIRE_EQ(a.flags, b.flags);
    INF_TEST_REQUIRE_EQ(a.required_symbol_mask, b.required_symbol_mask);
    INF_TEST_REQUIRE_EQ(a.supported_header_mask, b.supported_header_mask);
}

} // namespace

int main() {
    abi_layout_is_locked();
    enum_values_are_pinned();
    flag_bits_are_pinned();
    contract_is_published();
    contract_is_repeatable();
    INF_TEST_MAIN_RETURN();
}
