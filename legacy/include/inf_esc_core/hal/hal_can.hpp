#pragma once
/*
 * include/inf_esc_core/hal/hal_can.hpp
 * [placeholder-version: hal_can.hpp v1]
 *
 * Minimal CAN HAL interface for an input pipeline.
 * - No vendor headers here.
 * - Implementations live under src/hal/ (per MCU family).
 */

#include <cstdint>

namespace inf_esc_core::hal {

// Initialize CAN peripheral and filters to receive throttle frames.
void can_input_init() noexcept;

// Returns true if a new normalized throttle value (0.0..1.0) was latched
// since last read; if true, writes it into 'out' and clears the "new" flag.
bool can_input_fetch_normalized(float& out) noexcept;

// Optional: return a bitfield of auxiliary flags derived from CAN payload.
// If not used on the platform, return 0.
unsigned can_input_flags() noexcept;

} // namespace inf_esc_core::hal
