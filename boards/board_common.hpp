#pragma once
/**
 * @file board_common.hpp
 * @brief Family selector header for board-specific configuration.
 *
 * This header includes exactly one board header based on ESC_TARGET_* defines
 * set by CMake. It prevents pulling in unrelated boards (e.g. Remora) when
 * building for STM32G4, and vice versa.
 *
 * Expected compile definitions (set in CMake):
 *   - ESC_TARGET_STM32G4
 *   - ESC_TARGET_STM32F4
 *   - ESC_TARGET_STM32H7
 *   - ESC_TARGET_REMORA_AT32F421
 */

// STM32G4 (e.g. G431)
#if defined(ESC_TARGET_STM32G4)
  #include "stm32g4/board_stm32g431x.hpp"

// STM32F4 (e.g. F405)
#elif defined(ESC_TARGET_STM32F4)
  #include "stm32f4/board_stm32f405x.hpp"

// STM32H7 (e.g. H7 dual M4)
#elif defined(ESC_TARGET_STM32H7)
  #include "stm32h7/board_stm32h7_m4_dual.hpp"

// Remora AT32F421
#elif defined(ESC_TARGET_REMORA_AT32F421)
  #include "remora/board_remora_at32f421.hpp"

// No known target selected
#else
  #error "No ESC_TARGET_* compile definition set. Define one in CMake (e.g., ESC_TARGET_STM32G4)."
#endif
