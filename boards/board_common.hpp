#pragma once
/**
 * @file board_common.hpp
 * @brief Common board includes resolver and safe defaults for all supported MCU families.
 *
 * Supported:
 *   - STM32G4  (e.g., stm32g431x)
 *   - STM32F4  (e.g., stm32f405x)
 *   - STM32H7  (e.g., stm32h7_m4_dual)
 *   - AT32F4x1 / Remora ESC (e.g., remora_at32f421)
 */

#include <cstdint>
#include <cstdio>

#if defined(ESC_TARGET_STM32G4)
  #include "stm32g4/board_stm32g431x.hpp"
#elif defined(ESC_TARGET_STM32F4)
  #include "stm32f4/board_stm32f405x.hpp"
#elif defined(ESC_TARGET_STM32H7)
  #include "stm32h7/board_stm32h7_m4_dual.hpp"
#elif defined(ESC_TARGET_AT32F4X1) || defined(ESC_BOARD_REMORA)
  #include "remora/board_remora.hpp"
#else
  #warning "No specific ESC_TARGET_* macro defined – using generic defaults."
  namespace infinity::esc::board {
    inline constexpr const char* unknown_board = "Generic Board";
    struct BoardInfo {
      const char* name   = unknown_board;
      const char* family = "generic";
      uint32_t pwm_freq_hz = 20000;
      uint16_t deadtime_ns = 300;
    };
    inline constexpr BoardInfo info{};
    inline void init_board() { std::printf("Board init: %s\n", info.name); }
  }
#endif

// ===========================================================
// Common safety and info utilities
// ===========================================================
namespace infinity::esc::board {

    inline void print_info() {
      std::printf("Board: %s (family: %s)\n", info.name, info.family);
    }

  } // namespace infinity::esc::board
