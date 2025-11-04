#pragma once
/**
 * @file board_remora_v10.hpp
 * @brief Remora v1.0 ESC board mapping (AT32F421 family).
 *
 * Contains pin mappings, ADC channels, and peripheral configuration
 * used by firmware and simulation layers. Values are placeholders and
 * should be aligned with the actual schematic.
 *
 * All comments are in English.
 */

#include <cstdint>
#include <inf_esc_core/current_sense.hpp> // CurrentSenseConfig

// Keep this relative include so IDEs resolve it without extra search paths.
#include "../../mcu/at32f421/include/board_at32f421_common.hpp"

// Shared Remora reference constants (supply, current, etc.)
#if __has_include("../common/remora_reference.hpp")
  #include "../common/remora_reference.hpp"
#endif

// Optionally, pull shared current-sense defaults if present.
#if __has_include("../common/board_current_sense_defaults.hpp")
  #include "../common/board_current_sense_defaults.hpp"
  #define INF_ESC_HAS_REMORA_CS_DEFAULTS 1
#else
  #define INF_ESC_HAS_REMORA_CS_DEFAULTS 0
#endif

#if INF_ESC_HAS_REMORA_CS_DEFAULTS
// IDE hint: forward declare to help CLion resolve the fully qualified symbol.
// This has zero impact on codegen/linking.
namespace inf_esc { namespace board { namespace remora {
  inf_esc_core::CurrentSenseConfig default_current_sense();
}}}
#endif

namespace inf_esc_core::board {

/** @brief Board identification metadata. */
struct BoardInfo {
  const char* name        = "Remora v1.0";
  const char* family      = "AT32F421";
  uint32_t    pwm_freq_hz = 20000;  // placeholder
  uint16_t    deadtime_ns = 300;    // placeholder
};
inline constexpr BoardInfo info{};

/** @brief PWM output mapping (example: TIM1 CH1/2/3 complementary). */
struct PwmMap {
  int  tim_pwm       = 1;  // TIM1
  int  ch_u          = 1;
  int  ch_v          = 2;
  int  ch_w          = 3;
  bool complementary = true;
};
inline constexpr PwmMap pwm_map{};

/** @brief ADC raw channel indices. */
struct AdcMap {
  uint8_t ia   = 0;
  uint8_t ib   = 1;
  uint8_t vbus = 2;
  uint8_t temp = 3;
};
inline constexpr AdcMap adc_map{};

/** @brief UART configuration for telemetry/eCom. */
struct UartMap {
  int      uart_index = 2;       // USART2 (placeholder)
  uint32_t baud       = 115200;  // placeholder
};
inline constexpr UartMap uart_map{};

/** @brief Fault/BKIN presence. */
struct FaultPins {
  bool bkin_available = true;
};
inline constexpr FaultPins fault_pins{};

/** @brief Optional board-specific bring-up hook. */
inline void init_board() {
  // Keep empty for now; the MCU-common layer provides weak SystemInit().
}

#if INF_ESC_HAS_REMORA_CS_DEFAULTS
/** @brief Board-level default current-sense configuration (if available). */
inline inf_esc_core::CurrentSenseConfig current_sense_defaults() {
  // Source from Remora common defaults (fully-qualified to avoid ambiguity)
  return ::inf_esc::board::remora::default_current_sense();
}
#endif

} // namespace inf_esc_core::board
