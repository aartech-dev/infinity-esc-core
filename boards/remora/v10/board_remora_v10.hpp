#pragma once
/**
 * @file board_remora_v10.hpp
 * @brief Remora v1.0 ESC board mapping (AT32F421 family).
 *
 * Contains pin mappings, ADC channels, and peripheral configuration
 * used by firmware and simulation layers. Values are placeholders and
 * should be aligned with the actual schematic.
 *
 * All comments are in English.
 */

#include <cstdint>
#include <inf_esc_core/current_sense.hpp> // CurrentSenseConfig

// Keep this relative include so IDEs resolve it without extra search paths.
#include "../../mcu/at32f421/include/board_at32f421_common.hpp"

// Shared Remora reference constants (supply, current, etc.)
#if __has_include("../common/remora_reference.hpp")
  #include "../common/remora_reference.hpp"
#endif

// Optional: shared current-sense defaults for Remora family.
#if __has_include("../common/board_current_sense_defaults.hpp")
  #include "../common/board_current_sense_defaults.hpp"
  #define INF_ESC_HAS_REMORA_CS_DEFAULTS 1
#else
  #define INF_ESC_HAS_REMORA_CS_DEFAULTS 0
#endif

#if INF_ESC_HAS_REMORA_CS_DEFAULTS
// IDE forward decl to aid CLion resolution; no effect on codegen/link.
namespace inf_esc { namespace board { namespace remora {
  inf_esc_core::CurrentSenseConfig default_current_sense();
}}}
#endif

// Optional: Remora family FET profiles (AP90N03Q, AON7418, etc.)
#if __has_include("../common/fet_profiles_remora.hpp")
  #include "../common/fet_profiles_remora.hpp"
  #define INF_ESC_HAS_REMORA_FET_PROFILES 1
#else
  #define INF_ESC_HAS_REMORA_FET_PROFILES 0
#endif

namespace inf_esc_core::board {

/** @brief Board identification metadata. */
struct BoardInfo {
  const char* name        = "Remora v1.0";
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

#if INF_ESC_HAS_REMORA_CS_DEFAULTS
/** @brief Board-level default current-sense configuration (if available). */
inline CurrentSenseConfig current_sense_defaults() {
  // Source from Remora common defaults (fully-qualified to avoid ambiguity)
  return ::inf_esc::board::remora::default_current_sense();
}
#endif

// -----------------------------------------------------------------------------
// FET profile binding (names only → parameters via Remora family catalog)
// -----------------------------------------------------------------------------
/**
 * Remora v1.0 BOM (Oct 2024):
 *  - Output MOSFETs: AP90N03Q
 *  - Reverse/polarity FET: AON7418
 *
 * Only the names are fixed here. Parameter tables live in
 * boards/remora/common/fet_profiles_remora.hpp and are mapped to core via the
 * fet::board_hook adapter implemented in that header.
 */
inline constexpr const char* FET_OUTPUT_NAME  = "AP90N03Q";
inline constexpr const char* FET_REVERSE_NAME = "AON7418";

#if INF_ESC_HAS_REMORA_FET_PROFILES
// Convenience accessors for code that wants typed parameters (telemetry, limits).
inline const fet::Params* fet_output_params() {
  return ::inf_esc::board::remora::fet::by_name(FET_OUTPUT_NAME);
}
inline const fet::Params* fet_reverse_params() {
  return ::inf_esc::board::remora::fet::by_name(FET_REVERSE_NAME);
}
#endif

} // namespace inf_esc_core::board
