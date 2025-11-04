#pragma once
/**
 * @file board_remora_v12.hpp
 * @brief Remora v1.2 ESC board mapping (AT32F421 family).
 */

#include <cstdint>
#include <inf_esc_core/current_sense.hpp>

// Keep this relative include so IDEs resolve it without extra search paths.
#include "../../mcu/at32f421/include/board_at32f421_common.hpp"

// Shared Remora reference constants (supply, current, etc.)
#if __has_include("../common/remora_reference.hpp")
  #include "../common/remora_reference.hpp"
#endif

// Shared current-sense defaults (optional)
#if __has_include("../common/board_current_sense_defaults.hpp")
  #include "../common/board_current_sense_defaults.hpp"
  #define INF_ESC_HAS_REMORA_CS_DEFAULTS 1
#else
  #define INF_ESC_HAS_REMORA_CS_DEFAULTS 0
#endif

#if INF_ESC_HAS_REMORA_CS_DEFAULTS
namespace inf_esc { namespace board { namespace remora {
inf_esc_core::CurrentSenseConfig default_current_sense();
}}}
#endif

namespace inf_esc_core::board {

struct BoardInfo {
    const char* name        = "Remora v1.2";
    const char* family      = "AT32F421";
    uint32_t    pwm_freq_hz = 20000;
    uint16_t    deadtime_ns = 280;     // example tweak from v1.0
};
inline constexpr BoardInfo info{};

struct PwmMap {
    int  tim_pwm       = 1;   // TIM1
    int  ch_u          = 1;
    int  ch_v          = 2;
    int  ch_w          = 3;
    bool complementary = true;
};
inline constexpr PwmMap pwm_map{};

struct AdcMap {
    uint8_t ia   = 0;
    uint8_t ib   = 1;
    uint8_t vbus = 2;
    uint8_t temp = 3;
};
inline constexpr AdcMap adc_map{};

struct UartMap {
    int      uart_index = 2;       // USART2 (placeholder)
    uint32_t baud       = 115200;  // placeholder
};
inline constexpr UartMap uart_map{};

struct FaultPins {
    bool bkin_available = true;
};
inline constexpr FaultPins fault_pins{};

inline void init_board() {
    // Empty; MCU-common provides weak SystemInit().
}

#if INF_ESC_HAS_REMORA_CS_DEFAULTS
inline inf_esc_core::CurrentSenseConfig current_sense_defaults() {
    return ::inf_esc::board::remora::default_current_sense();
}
#endif

} // namespace inf_esc_core::board
