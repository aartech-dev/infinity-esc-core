#pragma once
/**
 * Header-only board facade with zero HAL includes to avoid include recursion.
 * Exposes a minimal, stable API under infinity_esc_core::board.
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

// Weak attribute helper (keeps toolchains happy)
#if defined(__has_cpp_attribute) && __has_cpp_attribute(gnu::weak)
  #define INF_WEAK [[gnu::weak]]
#elif defined(__GNUC__)
  #define INF_WEAK __attribute__((weak))
#else
  #define INF_WEAK
#endif

// -----------------------------------------------------------------------------
// Backward compatibility for old macros (temporary support). Map only if the
// new alias is NOT already provided on the command line to avoid redefinition.
// -----------------------------------------------------------------------------
#if defined(ESC_BOARD_REMORA_V1) && !defined(ESC_BOARD_REMORA_V10)
  #warning "Deprecated macro ESC_BOARD_REMORA_V1 detected! Use ESC_BOARD_REMORA_V10 instead."
  #define ESC_BOARD_REMORA_V10
#endif
#if defined(ESC_BOARD_REMORA_V2) && !defined(ESC_BOARD_REMORA_V12)
  #warning "Deprecated macro ESC_BOARD_REMORA_V2 detected! Use ESC_BOARD_REMORA_V12 instead."
  #define ESC_BOARD_REMORA_V12
#endif

// -----------------------------------------------------------------------------
// Unified board API
// -----------------------------------------------------------------------------
namespace infinity_esc_core::board {

  struct BoardStaticInfo {
    float     pwm_freq_hz;
    uint32_t  deadtime_ns;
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
    #warning "No known ESC_BOARD_REMORA_* macro defined — defaulting to 'Generic Board'."
    return "Generic Board";
#endif
  }

  // MCU family string
  inline const char* mcu_family() {
    return INFINITY_ESC_BOARD_MCU_FAMILY;
  }

  // Optional HW init hook (maybe implemented by MCU-specific code)
  extern "C" INF_WEAK void board_hw_init();

  // Safe board bring-up
  inline void board_init() {
    if (board_hw_init) {
      board_hw_init();
    }
  }

  // Static metadata (PWM frequency / deadtime)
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
