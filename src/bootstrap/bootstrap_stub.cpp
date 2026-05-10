/**
 * @file bootstrap_stub.cpp
 * @brief Generic Core-owned bootstrap contract stub TU.
 *
 * Publishes the stable bootstrap ABI / API and the bootloader header
 * family descriptor even before concrete board lanes bind their startup
 * / linker sources. Selected by CMake as the default backend
 * (INF_ESC_CORE_BOOTSTRAP_BACKEND=stub).
 *
 * Concurrency: get_contract / get_header_family_descriptor are read-only
 * accessors, called from boot validation paths only — never on the
 * inner-loop hot path.
 *
 * [placeholder-version: bootstrap_stub.cpp v2]
 */

#include <inf_esc_core/bootstrap/api/api_bootstrap.hpp>
#include <inf_esc_core/bootloader/api/api_bootloader_headers.hpp>

namespace bootstrap_api = inf_esc_core::bootstrap::api;
namespace bootloader_api = inf_esc_core::bootloader::api;

namespace {

constexpr bootstrap_api::BootstrapContract kBootstrapStubContract{
    0x49454243u, // "IEBC"
    1u,
    static_cast<std::uint32_t>(bootstrap_api::BootstrapLane::Unknown),
    bootstrap_api::kBootstrapFlagBoardBindingRequired |
        bootstrap_api::kBootstrapFlagOwnsVectorContract |
        bootstrap_api::kBootstrapFlagSupportsBootloaderHeaders |
        bootstrap_api::kBootstrapFlagRequiresReleaseValidation,
    static_cast<std::uint32_t>(bootstrap_api::BootstrapSlotPolicy::Unknown),
    static_cast<std::uint32_t>(bootstrap_api::BootstrapVectorPolicy::Unknown),
    bootstrap_api::kBootstrapSymbolIsrVectorSection |
        bootstrap_api::kBootstrapSymbolIsrVectorAlias |
        bootstrap_api::kBootstrapSymbolResetHandler |
        bootstrap_api::kBootstrapSymbolFlashRegion,
    bootloader_api::kBootloaderSupportedHeaderMaskV1,
    0u,
    0u,
    0u,
    0u,
    0u,
    0u,
    0u,
    0u,
    0u,
    0u,
    0u
};

} // namespace

extern "C" {

void inf_esc_core_bootstrap_api_rev_1() noexcept {
}

void inf_esc_core_bootstrap_get_contract(bootstrap_api::BootstrapContract* out) noexcept {
    if (!out) {
        return;
    }
    *out = kBootstrapStubContract;
}

void inf_esc_core_bootloader_header_family_api_rev_1() noexcept {
}

void inf_esc_core_bootloader_get_header_family_descriptor(
    bootloader_api::BootloaderHeaderFamilyDescriptor* out) noexcept {
    if (!out) {
        return;
    }
    *out = bootloader_api::kBootloaderHeaderFamilyV1;
}

} // extern "C"
