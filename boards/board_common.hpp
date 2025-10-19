#pragma once
/**
 * @file board_common.hpp
 * @brief Minimal common board abstraction for Infinity-ESC Core.
 *
 * This header provides:
 *  - Compile-time BOARD / FAMILY detection from TARGET_BOARD_* define
 *  - A tiny BoardInfo struct with name/family
 *  - Safe inline stubs for basic readings (voltage/current/temperature)
 *  - A lightweight init_board() hook
 *
 * Board-specific headers (e.g. stm32g4/board_stm32g431x.hpp) may include this
 * file and provide additional helpers. If they provide stronger (non-inline)
 * functions with the same signature, prefer different function names to avoid
 * ODR conflicts. The core can always call these inline stubs safely.
 */

#include <cstdint>

#if   defined(TARGET_BOARD_stm32g431x)
  #define INFINITY_ESC_BOARD_NAME   "stm32g431x"
  #define INFINITY_ESC_BOARD_FAMILY "stm32g4"
#elif defined(TARGET_BOARD_stm32g474x)
  #define INFINITY_ESC_BOARD_NAME   "stm32g474x"
  #define INFINITY_ESC_BOARD_FAMILY "stm32g4"
#elif defined(TARGET_BOARD_stm32f405x)
  #define INFINITY_ESC_BOARD_NAME   "stm32f405x"
  #define INFINITY_ESC_BOARD_FAMILY "stm32f4"
#elif defined(TARGET_BOARD_stm32h7_m4_dual)
  #define INFINITY_ESC_BOARD_NAME   "stm32h7_m4_dual"
  #define INFINITY_ESC_BOARD_FAMILY "stm32h7"
#elif defined(TARGET_BOARD_stm32h743x)
  #define INFINITY_ESC_BOARD_NAME   "stm32h743x"
  #define INFINITY_ESC_BOARD_FAMILY "stm32h7"
#else
  #define INFINITY_ESC_BOARD_NAME   "unknown"
  #define INFINITY_ESC_BOARD_FAMILY "unknown"
#endif

namespace infinity::esc::board {

struct BoardInfo {
  const char* name;
  const char* family;
};

inline constexpr BoardInfo info{
  INFINITY_ESC_BOARD_NAME,
  INFINITY_ESC_BOARD_FAMILY
};

inline void  init_board() noexcept {}
inline float read_voltage() noexcept { return 12.0f; }
inline float read_current() noexcept { return 0.0f; }
inline float read_temperature() noexcept { return 25.0f; }

struct Capabilities {
  bool has_can  : 1 {false};
  bool has_uart : 1 {true};
  bool has_ble  : 1 {false};
  bool has_imu  : 1 {false};
};
inline constexpr Capabilities caps{};

} // namespace infinity::esc::board
