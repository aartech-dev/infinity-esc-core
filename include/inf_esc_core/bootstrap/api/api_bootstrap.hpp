#pragma once
/**
 * @file api_bootstrap.hpp
 * @brief Generic bootstrap ABI / API contract for Core-owned startup
 *        ownership.
 *
 * Stable silicon-rim contract that describes how the MCU wakes from
 * reset and reaches the application image. The concrete board lane
 * binding (vector layout, reset handler, flash regions) is selected
 * outside this header; Core owns the contract only and publishes it as
 * the BootstrapContract record below. Board adapters fill in the
 * concrete addresses through the matching CMake selection.
 *
 * Concurrency: contract() is called once at startup (board init / boot
 * validation) and never on the inner-loop hot path. The backing record
 * is constant once published.
 *
 * [placeholder-version: api_bootstrap.hpp v2]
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

// Core bootstrap ABI is single-slot only. Any extended slot policies
// are downstream concerns and live outside Core; the Core enum below
// stays minimal and never references them.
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

static_assert(sizeof(BootstrapContract) == 76,
    "BootstrapContract ABI size must be 76 bytes (19 u32); bump rev symbol on intentional change");
static_assert(alignof(BootstrapContract) == 4,
    "BootstrapContract must be 4-byte aligned to match wire layout");

namespace detail {

extern "C" {

void inf_esc_core_bootstrap_api_rev_1() noexcept;
void inf_esc_core_bootstrap_get_contract(BootstrapContract* out) noexcept;

} // extern "C"

} // namespace detail

inline BootstrapContract contract() noexcept {
    // Linker-pinned revision gate: direct call replaces the older
    // volatile-pointer trick and survives LTO/DCE. A missing or
    // mismatched bootstrap backend fails to link instead of producing
    // UB at runtime.
    detail::inf_esc_core_bootstrap_api_rev_1();

    BootstrapContract out{};
    detail::inf_esc_core_bootstrap_get_contract(&out);
    return out;
}

} // namespace inf_esc_core::bootstrap::api
