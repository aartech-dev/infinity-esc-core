#pragma once
/**
 * @file board_remora_v20.hpp
 * @brief Remora v2.0 ESC board mapping (MCU-family agnostic).
 *
 * This is a placeholder mapping for the upcoming Remora 2.0 hardware.
 * Adjust PWM frequency, deadtime, and peripheral maps when the final
 * schematic/pinout is available.
 */

#include <cstdint>

// Try to include an MCU-common header for better IDE indexing.
// Keep relative paths so they resolve without extra include dirs.
#if __has_include("../../mcu/at32f421/include/board_at32f421_common.hpp")
  #include "../../mcu/at32f421/include/board_at32f421_common.hpp"
  #define REMORA_V20_FAMILY_STR "AT32F421"
#elif __has_include("../../mcu/stm32g4/include/board_stm32g4_common.hpp")
  #include "../../mcu/stm32g4/include/board_stm32g4_common.hpp"
  #define REMORA_V20_FAMILY_STR "STM32G4"
#elif __has_include("../../mcu/stm32f4/include/board_stm32f4_common.hpp")
  #include "../../mcu/stm32f4/include/board_stm32f4_common.hpp"
  #define REMORA_V20_FAMILY_STR "STM32F4"
#elif __has_include("../../mcu/stm32h7/include/board_stm32h7_common.hpp")
  #include "../../mcu/stm32h7/include/board_stm32h7_common.hpp"
  #define REMORA_V20_FAMILY_STR "STM32H7"
#else
  // Fallback when no MCU-common header is present in the tree.
  #define REMORA_V20_FAMILY_STR "Unknown"
#endif

// Optionally, import shared current-sense defaults if present.
#if __has_include("../common/board_current_sense_defaults.hpp")
  #include "../common/board_current_sense_defaults.hpp"
  #define INFINITY_ESC_HAS_REMORA_CS_DEFAULTS 1
#else
  #define INFINITY_ESC_HAS_REMORA_CS_DEFAULTS 0
#endif

namespace infinity::esc::board {

struct BoardInfo {
  const char* name        = "Remora v2.0";
  const char* family      = REMORA_V20_FAMILY_STR;
  uint32_t    pwm_freq_hz = 20000;  // placeholder: 20 kHz carrier
  uint16_t    deadtime_ns = 300;    // placeholder: tune per gate driver
};
inline constexpr BoardInfo info{};

/** @brief PWM channel/timer mapping (provisional). */
struct PwmMap {
  int  tim_pwm       = 1;   // e.g. TIM1
  int  ch_u          = 1;   // CH1
  int  ch_v          = 2;   // CH2
  int  ch_w          = 3;   // CH3
  bool complementary = true;
};
inline constexpr PwmMap pwm_map{};

/** @brief ADC raw channel indices (provisional). */
struct AdcMap {
  uint8_t ia   = 0;
  uint8_t ib   = 1;
  uint8_t vbus = 2;
  uint8_t temp = 3;
};
inline constexpr AdcMap adc_map{};

/** @brief UART configuration for telemetry/eCom (provisional). */
struct UartMap {
  int      uart_index = 2;        // e.g. USART2
  uint32_t baud       = 115200;   // default
};
inline constexpr UartMap uart_map{};

/** @brief Fault/BKIN presence (provisional). */
struct FaultPins {
  bool bkin_available = true;
};
inline constexpr FaultPins fault_pins{};

/** @brief Optional board-specific bring-up hook. */
inline void init_board() {
  // Keep empty; rely on MCU-common SystemInit()/HAL init elsewhere.
}

#if INFINITY_ESC_HAS_REMORA_CS_DEFAULTS
/** @brief Board-level default current-sense configuration (if available). */
inline auto current_sense_defaults() {
  return infinity::esc::board::remora::default_current_sense();
}
#endif

} // namespace infinity::esc::board
