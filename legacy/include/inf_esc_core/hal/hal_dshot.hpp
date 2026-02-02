#pragma once
/*
 * include/inf_esc_core/hal/hal_dshot.hpp
 * [placeholder-version: hal_dshot.hpp v1]
 *
 * Minimal HAL-facing DShot interface.
 * - No vendor headers here.
 * - Implementations live under src/hal/ (per MCU family).
 *
 * Responsibilities:
 *   - Configure timer/DMA capture for DShot input.
 *   - Expose a lightweight API to fetch the latest captured word.
 *   - (Optional) allow ISR/DMA hook wiring if needed by the platform.
 */

#include <cstdint>

namespace inf_esc_core::hal {

/**
 * Initialize the MCU-specific DShot capture pipeline.
 * Must configure timers, input capture, DMA, and enable IRQs as required.
 * Safe to call once during early bring-up (after clocks are ready).
 */
void dshot_init() noexcept;

/**
 * Return the latest captured 16-bit DShot frame word.
 * Layout (typical DShot150/300/600/1200, MSB..LSB):
 *   [15:4] payload (11-bit throttle + 1 telemetry flag bit)
 *   [ 3:0] checksum (XOR-nibbles of the payload)
 *
 * The decoder (in hw layer) is responsible for checksum verification and
 * mapping the throttle to normalized range.
 */
uint16_t dshot_read_word() noexcept;

/**
 * Optional: notify the HAL that DMA/IC just updated a new word.
 * Platforms that use explicit callbacks may call this from ISR to allow
 * the HAL to rotate buffers or perform very light bookkeeping.
 * Default implementations may be empty.
 */
void dshot_on_dma_isr() noexcept;

} // namespace inf_esc_core::hal
