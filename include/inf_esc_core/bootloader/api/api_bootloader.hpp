#pragma once
/**
 * @file api_bootloader.hpp
 * @brief Bootloader ABI surface (Core optional module).
 *
 * Application-level image manager contract: image slot identity, in-slot
 * state (pending update / health / run count / crc), and a fixed flash
 * layout descriptor. Stable wire layout for both on-target firmware and
 * any host-side validation tool that needs to read it back.
 *
 * Concurrency: get/set are called from boot validation code or from a
 * dedicated update task, never on the inner-loop hot path.
 *
 * [placeholder-version: api_bootloader.hpp v2]
 */

#include <cstdint>

namespace inf_esc_core::bootloader::api {

// Core's bootloader ABI is single-slot only. Any extended slot policies
// are downstream concerns and live outside Core; the Core enum below
// stays minimal and never references them.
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

static_assert(sizeof(BootloaderState) == 16,
    "BootloaderState ABI size must be 16 bytes; bump rev symbol on intentional change");
static_assert(alignof(BootloaderState) == 4,
    "BootloaderState must be 4-byte aligned to match wire layout");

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

static_assert(sizeof(BootloaderFlashLayout) == 40,
    "BootloaderFlashLayout ABI size must be 40 bytes (10 u32); bump rev symbol on intentional change");
static_assert(alignof(BootloaderFlashLayout) == 4,
    "BootloaderFlashLayout must be 4-byte aligned to match wire layout");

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
