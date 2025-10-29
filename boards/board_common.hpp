#pragma once
/**
 * @file board_common.hpp
 * @brief Unified board facade: selects MCU/board headers and exposes a
 *        minimal, stable API for examples and tools.
 *
 * Exposed API (namespace infinity::esc::board):
 *  - const char* board_name();
 *  - const char* mcu_family();
 *  - void        board_init();
 *  - float       board_read_voltage();   // V
 *  - float       board_read_current();   // A (0.0f if not available)
 *  - float       board_read_temperature();// °C (fallback via HAL)
 */

#include <cstdint>
#include <infinity_esc_core/hal_stm32.hpp>  // HAL fallbacks (host-safe)

// ----------------------------- MCU select ------------------------------

#if defined(ESC_MCU_AT32F421)
  #include "mcu/at32f421/include/board_at32f421_common.hpp"
  #define INFINITY_ESC_BOARD_MCU_FAMILY "AT32F421"
#elif defined(ESC_MCU_STM32G4)
  #define INFINITY_ESC_BOARD_MCU_FAMILY "STM32G4"
#elif defined(ESC_MCU_STM32F4)
  #define INFINITY_ESC_BOARD_MCU_FAMILY "STM32F4"
#elif defined(ESC_MCU_STM32H7)
  #define INFINITY_ESC_BOARD_MCU_FAMILY "STM32H7"
#else
  #define INFINITY_ESC_BOARD_MCU_FAMILY "Unknown"
#endif

// ---------------------------- Board select -----------------------------

#if defined(ESC_BOARD_REMORA_V1)
  #include "remora/v1/board_remora_v1.hpp"
#elif defined(ESC_BOARD_REMORA_V2)
  #include "remora/v2/board_remora_v2.hpp"
#endif

// --------------------------- Board facade ------------------------------

namespace infinity::esc::board {

/** @brief Return a human-readable board name. */
inline const char* board_name() {
#if defined(ESC_BOARD_REMORA_V1)
  return "Remora v1";
#elif defined(ESC_BOARD_REMORA_V2)
  return "Remora v2";
#else
  return "Generic Board";
#endif
}

/** @brief Return MCU family string for diagnostics. */
inline const char* mcu_family() {
  return INFINITY_ESC_BOARD_MCU_FAMILY;
}

/**
 * @brief Safe bring-up: call MCU-level init if available, otherwise HAL.
 */
inline void board_init() {
#if defined(ESC_MCU_AT32F421) && defined(INFINITY_ESC_HAS_AT32F421_INIT)
  infinity::esc::mcu::at32f421::init_mcu();
#else
  // Host/unknown MCU fallback keeps examples runnable.
  infinity::esc::hal::init();
#endif
}

/** @brief Read system voltage (Vbus). HAL fallback if not provided. */
inline float board_read_voltage() {
  infinity::esc::hal::AdcSample s{};
  infinity::esc::hal::adc_read_latest(s);
  return s.v_bus;
}

/** @brief Read system current (A). Default 0.0f if not provided. */
inline float board_read_current() {
  return 0.0f;
}

/** @brief Read temperature (°C). HAL fallback via ADC sample. */
inline float board_read_temperature() {
  infinity::esc::hal::AdcSample s{};
  infinity::esc::hal::adc_read_latest(s);
  return s.temp_c;
}

} // namespace infinity::esc::board
