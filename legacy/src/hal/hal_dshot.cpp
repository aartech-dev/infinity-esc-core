#include <inf_esc_core/hal/hal_dshot.hpp>

namespace inf_esc_core::hal {

void dshot_init() noexcept {
    // Configure MCU-specific timers/DMA for DShot input
    // (Implementation per STM32F4/G4/AT32 family)
}

uint16_t dshot_read_word() noexcept {
    // Return the latest captured 16-bit DShot word from DMA buffer
    return 0; // placeholder
}

} // namespace inf_esc_core::hal
