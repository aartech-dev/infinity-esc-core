#pragma once
/**
 * @file flash_layout.hpp
 * @brief Logical flash layout for AT32F421 with bootloader and A/B slots.
 *
 * This header defines addresses and sizes used by the boot/update flow.
 * Single source of truth for linker scripts, updater, and boot-control.
 */

#include <cstdint>
#include <cstddef>

namespace infinity_esc_core::flash {

    // Device geometry (AT32F421 maximum; adjust if using a smaller part)
    inline constexpr std::uint32_t FLASH_BASE   = 0x08000000u;
    inline constexpr std::size_t   FLASH_BYTES  = 128 * 1024;   // 128 KiB
    inline constexpr std::size_t   PAGE_BYTES   = 2048;         // 2 KiB pages (typical)

    // Regions (round to page boundaries)
    inline constexpr std::size_t   BL_BYTES     = 16 * 1024;    // 16 KiB
    inline constexpr std::size_t   APPA_BYTES   = 52 * 1024;    // 52 KiB
    inline constexpr std::size_t   APPB_BYTES   = 52 * 1024;    // 52 KiB
    inline constexpr std::size_t   CFG_BYTES    = 8  * 1024;    // 8  KiB (last)

    // Region bases
    inline constexpr std::uint32_t BL_BASE   = FLASH_BASE + 0x00000u;         // 0x08000000
    inline constexpr std::uint32_t APPA_BASE = FLASH_BASE + BL_BYTES;          // 0x08004000
    inline constexpr std::uint32_t APPB_BASE = APPA_BASE + APPA_BYTES;         // 0x08012000
    inline constexpr std::uint32_t CFG_BASE  = APPB_BASE + APPB_BYTES;         // 0x0801E000

    static_assert(BL_BYTES + APPA_BYTES + APPB_BYTES + CFG_BYTES == FLASH_BYTES,
                  "Flash regions must sum to FLASH_BYTES");

    // Vector table offset inside an application image
    inline constexpr std::uint32_t VTOR_APP_OFFSET = 0x0000u;

    // Slot enumeration
    enum class Slot : std::uint8_t { AppA = 0, AppB = 1 };

    // Return base address for a slot
    inline constexpr std::uint32_t slot_base(Slot s) {
        return (s == Slot::AppA) ? APPA_BASE : APPB_BASE;
    }

    // Return size for a slot
    inline constexpr std::size_t slot_bytes(Slot s) {
        return (s == Slot::AppA) ? APPA_BYTES : APPB_BYTES;
    }

} // namespace infinity_esc_core::flash
