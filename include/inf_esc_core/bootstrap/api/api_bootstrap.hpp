#pragma once
/*
 * @file api_bootstrap.hpp
 * @brief Generic bootstrap ABI/API contract for Core-owned startup ownership.
 *
 * The concrete board lane binding is selected outside this header. Core owns
 * the stable contract only; public/private lanes bind to it with thin board
 * adapters.
 *
 * [placeholder-version: api_bootstrap.hpp v1]
 */

#include <cstdint>

namespace inf_esc_core::bootstrap::api {

enum class BootstrapLane : std::uint32_t {
    Unknown = 0,
    PublicHal = 1,
    PrivateRegister = 2
};

enum class BootstrapVectorPolicy : std::uint32_t {
    Unknown = 0,
    FixedAtImageBase = 1,
    RelocateViaVtor = 2
};

// Core bootstrap ABI is single-slot only. DualSlot policies are an Engine
// extension (see esc.engine/include/inf_esc_engine/bootloader/api/
// api_bootloader_dual_slot.hpp).
enum class BootstrapSlotPolicy : std::uint32_t {
    Unknown = 0,
    SingleImage = 1,
    SingleSlotLatch = 2
};

enum : std::uint32_t {
    kBootstrapFlagBoardBindingRequired = 1u << 0,
    kBootstrapFlagOwnsVectorContract = 1u << 1,
    kBootstrapFlagSupportsBootloaderHeaders = 1u << 2,
    kBootstrapFlagRequiresReleaseValidation = 1u << 3
};

enum : std::uint32_t {
    kBootstrapSymbolIsrVectorSection = 1u << 0,
    kBootstrapSymbolIsrVectorAlias = 1u << 1,
    kBootstrapSymbolResetHandler = 1u << 2,
    kBootstrapSymbolFlashRegion = 1u << 3
};

struct BootstrapContract {
    std::uint32_t contract_magic;
    std::uint32_t contract_revision;
    std::uint32_t lane;
    std::uint32_t flags;
    std::uint32_t slot_policy;
    std::uint32_t vector_policy;
    std::uint32_t required_symbol_mask;
    std::uint32_t supported_header_mask;
    std::uint32_t flash_base;
    std::uint32_t flash_bytes;
    std::uint32_t boot_base;
    std::uint32_t boot_bytes;
    std::uint32_t app_base;
    std::uint32_t app_bytes;
    std::uint32_t parameter_base;
    std::uint32_t parameter_bytes;
    std::uint32_t page_bytes;
    std::uint32_t vector_alignment_bytes;
    std::uint32_t vtor_app_offset;
};

namespace detail {

extern "C" {

void inf_esc_core_bootstrap_api_rev_1() noexcept;
void inf_esc_core_bootstrap_get_contract(BootstrapContract* out) noexcept;

} // extern "C"

} // namespace detail

inline BootstrapContract contract() noexcept {
    void (*volatile rev)() noexcept = &detail::inf_esc_core_bootstrap_api_rev_1;
    (void)rev;

    BootstrapContract out{};
    detail::inf_esc_core_bootstrap_get_contract(&out);
    return out;
}

} // namespace inf_esc_core::bootstrap::api
