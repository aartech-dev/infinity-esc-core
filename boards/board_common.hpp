#pragma once
/**
 * @file board_common.hpp
 * @brief Family selector and minimal facade expected by examples.
 *
 * This header includes the family-specific board header based on ESC_TARGET_*
 * compile definitions and guarantees a stable, minimal facade:
 *   - namespace infinity::esc::board {
 *       struct { const char* name; const char* family; } info;
 *       void  init_board();
 *       float read_voltage();     // Vbus (V)
 *       float read_current();     // Ibus or proxy (A) if available, else 0
 *       float read_temperature(); // board temp (°C) if available, else 0
 *     }
 *
 * Family headers can optionally override these via ODR; otherwise the inline
 * fallback implementations here will be used (reading host stubs via HAL).
 */

#include <cstdint>
#include <cstring>

#include <infinity_esc_core/hal_stm32.hpp>   // HAL facade for fallbacks

// ------------------------- Family selection -------------------------

#if defined(ESC_TARGET_STM32G4)
  #define INFINITY_ESC_BOARD_FAMILY_NAME "stm32g4"
  #include "stm32g4/board_stm32g431x.hpp"

#elif defined(ESC_TARGET_STM32F4)
  #define INFINITY_ESC_BOARD_FAMILY_NAME "stm32f4"
  #include "stm32f4/board_stm32f405x.hpp"

#elif defined(ESC_TARGET_STM32H7)
  #define INFINITY_ESC_BOARD_FAMILY_NAME "stm32h7"
  #include "stm32h7/board_stm32h7_m4_dual.hpp"

#elif defined(ESC_TARGET_REMORA_AT32F421)
  #define INFINITY_ESC_BOARD_FAMILY_NAME "remora"
  #include "remora/board_remora_at32f421.hpp"

#else
  #error "No ESC_TARGET_* compile definition set. Define one in CMake (e.g., ESC_TARGET_STM32G4)."
#endif

// ---------------------- Minimal board facade ------------------------

namespace infinity::esc::board {

  /**
   * @brief Board identity exposed to examples/tools.
   *
   * Family headers may provide their own definition with the same name to
   * override these defaults (ODR link-time resolution). These inline
   * constexpr defaults ensure builds succeed even if a family header only
   * defines pinmaps and not metadata/utilities.
   */
  struct BoardInfo {
    const char* name;
    const char* family;
  };

  // Default identity derived from family macro. Family headers can provide
  // a non-inline definition with more specific "name".
  inline constexpr BoardInfo info{
  #if defined(ESC_TARGET_STM32G4)
    "STM32G431 (generic)", INFINITY_ESC_BOARD_FAMILY_NAME
  #elif defined(ESC_TARGET_STM32F4)
    "STM32F405 (generic)", INFINITY_ESC_BOARD_FAMILY_NAME
  #elif defined(ESC_TARGET_STM32H7)
    "STM32H7 M4 (generic)", INFINITY_ESC_BOARD_FAMILY_NAME
  #elif defined(ESC_TARGET_REMORA_AT32F421)
    "Remora AT32F421 (generic)", INFINITY_ESC_BOARD_FAMILY_NAME
  #else
    "Unknown", "unknown"
  #endif
  };

  /**
   * @brief Safe board init used by examples.
   *
   * Family headers can provide a stronger init (clock, GPIO, drivers).
   * The fallback brings up the HAL stubs to keep host/CI examples running.
   */
  inline void init_board() {
    infinity::esc::hal::init();
  }

  /**
   * @brief Read board/system voltage (Vbus). Fallback reads HAL ADC snapshot.
   */
  inline float read_voltage() {
    infinity::esc::hal::AdcSample s{};
    infinity::esc::hal::adc_read_latest(s);
    return s.v_bus;
  }

  /**
   * @brief Read board current (A). Fallback returns 0 if not available.
   * You can map to shunt-measured ibus in family headers if desired.
   */
  inline float read_current() {
    // If a family header wants to do better, it can provide its own
    // non-inline definition and link will resolve to that one.
    return 0.0f;
  }

  /**
   * @brief Read board temperature (°C). Fallback reads HAL ADC snapshot.
   */
  inline float read_temperature() {
    infinity::esc::hal::AdcSample s{};
    infinity::esc::hal::adc_read_latest(s);
    return s.temp_c;
  }

} // namespace infinity::esc::board
