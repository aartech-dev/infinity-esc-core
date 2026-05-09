#pragma once
/**
 * @file api_bootloader.hpp
 * @brief Bootloader ABI surface (Core optional module).
 *
 * [placeholder-version: api_bootloader.hpp v1]
 */

#include <cstdint>

namespace inf_esc_core::bootloader::api {

// Core's bootloader ABI is single-slot only. Slot layouts beyond AppA are
// commercial Engine territory (see esc.engine/include/inf_esc_engine/
// bootloader/api/api_bootloader_dual_slot.hpp). Engine extensions sit
// alongside this Core ABI - they do NOT wrap or replace it.
enum class BootloaderSlot : std::uint8_t {
    AppA = 0
};

struct BootloaderState {
    std::uint32_t magic;
    std::uint8_t active_slot;
    std::uint8_t pending;
    std::uint8_t health_a;
    std::uint8_t reserved0;
    std::uint32_t run_count_a;
    std::uint32_t crc;
};

struct BootloaderFlashLayout {
    std::uint32_t flash_base;
    std::uint32_t flash_bytes;
    std::uint32_t page_bytes;
    std::uint32_t bl_base;
    std::uint32_t bl_bytes;
    std::uint32_t appa_base;
    std::uint32_t appa_bytes;
    std::uint32_t cfg_base;
    std::uint32_t cfg_bytes;
    std::uint32_t vtor_app_offset;
};

} // namespace inf_esc_core::bootloader::api

extern "C" {

void inf_esc_core_bootloader_api_rev_1() noexcept;

void inf_esc_core_bootloader_get_state(inf_esc_core::bootloader::api::BootloaderState* out) noexcept;
void inf_esc_core_bootloader_set_state(const inf_esc_core::bootloader::api::BootloaderState* st) noexcept;

std::uint8_t inf_esc_core_bootloader_active_slot() noexcept;
void inf_esc_core_bootloader_mark_ok() noexcept;
void inf_esc_core_bootloader_mark_fail() noexcept;

void inf_esc_core_bootloader_get_flash_layout(inf_esc_core::bootloader::api::BootloaderFlashLayout* out) noexcept;

std::uint32_t inf_esc_core_bootloader_export_header_family(std::uint8_t* out_bytes,
                                                           std::uint32_t capacity_bytes) noexcept;

} // extern "C"
