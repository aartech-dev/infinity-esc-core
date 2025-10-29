#pragma once
/**
 * @file board_remora_v1.hpp
 * @brief Remora v1 ESC board mapping (AT32F421 family).
 *
 * Contains pin mappings, ADC channels, and peripheral configuration
 * used by firmware and simulation layers. Values are placeholders and
 * should be aligned with the actual schematic.
 */

#include <cstdint>

// Keep this relative include so IDEs resolve it even without configured search paths.
#include "../../mcu/at32f421/include/board_at32f421_common.hpp"
// Common current-sense defaults shared across Remora variants.
#include "../common/board_current_sense_defaults.hpp"

namespace infinity::esc::board {

/** @brief Board identification metadata. */
struct BoardInfo {
  const char* name        = "Remora v1";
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

/** @brief Board-level default current-sense configuration. */
inline auto current_sense_defaults() {
  return infinity::esc::board::remora::default_current_sense();
}

} // namespace infinity::esc::board
