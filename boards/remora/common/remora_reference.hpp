#pragma once
/**
 * @file remora_reference.hpp
 * @brief Shared Remora hardware reference facts (apply across v1.x/v2.0 unless overridden).
 *
 * Facts from the designer:
 *  - MCU: AT32F421G8U7
 *  - Follows ESCape32 reference pin mapping
 *  - Supply voltage <= 18 V
 *  - Typical current < 40 A (powerful motors ~20 A; higher bursts heat FETs)
 *  - Temp sensor: N/A (no on-board temp)
 *  - Bootloader @0x08000000, firmware @0x08001000 (ESCape32 flow)
 */

#include <cstdint>

namespace remora_ref {

// Supply & current capability
inline constexpr float  SUPPLY_V_MAX      = 18.0f;
inline constexpr float  TYP_CURRENT_A_MAX = 40.0f;   // guideline
inline constexpr float  COMMON_RUN_A      = 20.0f;   // “easily consume”
inline constexpr bool   TEMP_SENSOR_NA    = true;

// Boot mapping used by their toolchain
inline constexpr std::uint32_t BOOT_ADDR = 0x08000000u;
inline constexpr std::uint32_t FW_ADDR   = 0x08001000u;

// MCU part (for docs / telemetry / sanity)
inline constexpr const char* MCU_PART = "AT32F421G8U7";

// Marker for “follows ESCape32 reference pin mapping”
inline constexpr bool FOLLOWS_ESCAPE32_PINS = true;

} // namespace remora_ref
