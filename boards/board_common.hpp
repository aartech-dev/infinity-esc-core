#pragma once
/**
 * Header-only board facade without HAL includes (prevents include recursion).
 * Stable API under infinity_esc_core::board and MSVC-safe (no weak symbols).
 *
 * Exposed API:
 *   - const char* board_name();
 *   - const char* mcu_family();
 *   - void        board_init();                 // calls optional init hook if set
 *   - void        board_register_hw_init(void(*)()); // set optional init hook
 *   - inline constexpr BoardStaticInfo info;    // PWM freq & deadtime
 *
 * Back-compat:
 *   ESC_BOARD_REMORA_V1  -> ESC_BOARD_REMORA_V10
 *   ESC_BOARD_REMORA_V2  -> ESC_BOARD_REMORA_V12
 */

#include <cstdint>

// MCU family selection via compile flags
#if defined(ESC_MCU_AT32F421)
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

// Backward-compat macro aliases (map only if new not already defined)
#if defined(ESC_BOARD_REMORA_V1) && !defined(ESC_BOARD_REMORA_V10)
  #pragma message("Warning: ESC_BOARD_REMORA_V1 is deprecated. Use ESC_BOARD_REMORA_V10.")
  #define ESC_BOARD_REMORA_V10
#endif
#if defined(ESC_BOARD_REMORA_V2) && !defined(ESC_BOARD_REMORA_V12)
  #pragma message("Warning: ESC_BOARD_REMORA_V2 is deprecated. Use ESC_BOARD_REMORA_V12.")
  #define ESC_BOARD_REMORA_V12
#endif

namespace infinity_esc_core::board {

struct BoardStaticInfo {
  float    pwm_freq_hz;
  uint32_t deadtime_ns;
};

// Compile-time board name
inline const char* board_name() {
#if defined(ESC_BOARD_REMORA_V10)
  return "Remora v1.0";
#elif defined(ESC_BOARD_REMORA_V12)
  return "Remora v1.2";
#elif defined(ESC_BOARD_REMORA_V20)
  return "Remora v2.0";
#else
  return "Generic Board";
#endif
}

// MCU family string
inline const char* mcu_family() {
  return INFINITY_ESC_BOARD_MCU_FAMILY;
}

// -----------------------------------------------------------------------------
// Optional HW init hook (header-inline, MSVC-safe; no weak symbols).
// Board/MCU-specific code may register a hook at startup.
// -----------------------------------------------------------------------------
using init_hook_t = void(*)();

inline init_hook_t& hw_init_hook() {
  static init_hook_t hook = nullptr;
  return hook;
}

inline void board_register_hw_init(init_hook_t fn) {
  hw_init_hook() = fn;
}

inline void board_init() {
  if (auto fn = hw_init_hook()) { fn(); }
}

// -----------------------------------------------------------------------------
// Static metadata (PWM frequency / deadtime)
// -----------------------------------------------------------------------------
#if defined(ESC_BOARD_REMORA_V10)
inline constexpr BoardStaticInfo info{ 20000.0f, 500U };
#elif defined(ESC_BOARD_REMORA_V12)
inline constexpr BoardStaticInfo info{ 20000.0f, 450U };
#elif defined(ESC_BOARD_REMORA_V20)
inline constexpr BoardStaticInfo info{ 25000.0f, 400U };
#else
inline constexpr BoardStaticInfo info{ 16000.0f, 400U };
#endif

} // namespace infinity_esc_core::board
