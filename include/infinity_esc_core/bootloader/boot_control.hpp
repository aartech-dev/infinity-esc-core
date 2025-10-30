#pragma once
/**
 * @file boot_control.hpp
 * @brief Health/activation gate, A/B slot selection and rollback hooks.
 *
 * Host build provides a simple in-memory stub. MCU build should persist
 * state into the CFG (Config/State) area defined by flash_layout.hpp.
 */

#include <cstdint>
#include "infinity_esc_core/bootloader/flash_layout.hpp"

namespace infinity_esc_core::boot {

    // High-level activation state stored in the CFG region
    struct BootState {
        std::uint32_t magic      = 0x42535431u;    // "BST1"
        std::uint8_t  activeSlot = static_cast<std::uint8_t>(flash::Slot::AppA);
        std::uint8_t  pending    = 0;              // 1 => try another slot once
        std::uint8_t  healthA    = 1;              // 1 => last run OK
        std::uint8_t  healthB    = 1;              // 1 => last run OK
        std::uint32_t runCountA  = 0;
        std::uint32_t runCountB  = 0;
        std::uint32_t crc        = 0;
    };

    bool load_state(BootState& out);               // read from CFG (stub on host)
    bool store_state(const BootState& st);         // write to CFG (stub on host)

    flash::Slot active_slot();                     // resolved current slot
    void mark_boot_ok();                           // mark the current slot healthy
    void mark_boot_fail_and_request_rollback();    // request switching to another slot

    // Immediate selection helpers
    inline flash::Slot other(flash::Slot s) {
        return (s == flash::Slot::AppA) ? flash::Slot::AppB : flash::Slot::AppA;
    }

} // namespace infinity_esc_core::boot
