#pragma once
/*
 * include/inf_esc_core/board_api.hpp
 * [placeholder-version: board_api.hpp v5]
 *
 * HAL-free, vendor-agnostic board API for Infinity-ESC Core (namespace inf_esc_core).
 * Vendors live under boards/<vendor>/ and only provide macros + optional init hook.
 * MCU family selection is centralized in include/inf_esc_core/mcu/mcu_select.hpp.
 *
 * Stable API:
 *   - const char* board_name();                      // default "Generic Board"
 *   - const char* mcu_family();                      // "AT32F421", "STM32G4", ...
 *   - void        board_register_hw_init(void(*)()); // optional init hook
 *   - void        board_init();                      // invokes optional init hook
 *   - inline constexpr BoardStaticInfo info;         // PWM freq & deadtime (macros override)
 */

#include <cstdint>
#include <inf_esc_core/mcu/mcu_select.hpp>

namespace inf_esc_core::board {

struct BoardStaticInfo {
  float         pwm_freq_hz;
  std::uint32_t deadtime_ns;
};

// Vendors may define before including this header:
//   ESC_BOARD_NAME            -> const char* literal
//   ESC_BOARD_INFO_PWM_HZ     -> float literal
//   ESC_BOARD_INFO_DT_NS      -> uint32_t literal

inline const char* board_name() {
#ifdef ESC_BOARD_NAME
  return ESC_BOARD_NAME;
#else
  return "Generic Board";
#endif
}

inline const char* mcu_family() {
  return INF_ESC_BOARD_MCU_FAMILY;
}

// -----------------------
// Optional HW init hook
// -----------------------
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

// -----------------------
// Static metadata
// -----------------------
#ifndef ESC_BOARD_INFO_PWM_HZ
#  define ESC_BOARD_INFO_PWM_HZ 16000.0f
#endif
#ifndef ESC_BOARD_INFO_DT_NS
#  define ESC_BOARD_INFO_DT_NS  400U
#endif

inline constexpr BoardStaticInfo info{
  ESC_BOARD_INFO_PWM_HZ,
  ESC_BOARD_INFO_DT_NS
};

} // namespace inf_esc_core::board
