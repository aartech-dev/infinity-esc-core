#pragma once
/*
 * Digital Shot (DShot) signal decoder.
 * Converts incoming bitstream to normalized throttle (0.0–1.0).
 * MCU-specific DMA/Timer setup is delegated to hal_dshot.cpp.
 */

#include <cstdint>

namespace inf_esc_core::hw {

struct DShotFrame {
    uint16_t raw_value;  // 11-bit throttle + telemetry bit
    bool     telemetry;  // telemetry request flag
    bool     valid;      // checksum OK
};

class DShotDecoder {
public:
    void init() noexcept;       // configure timers/DMA (via HAL)
    void on_dma_update() noexcept; // called from ISR/DMA callback
    DShotFrame last_frame() const noexcept;
    float throttle_normalized() const noexcept; // 0.0–1.0 mapped
};

} // namespace inf_esc_core::hw
