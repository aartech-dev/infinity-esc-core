#pragma once
/**
 * @file board_remora_v2.hpp
 * @brief Remora v2 board mapping based on AT32F421 MCU.
 *
 * Placeholder configuration for v2; tweak values when the v2 schematic
 * and pinout are finalized.
 */

#include <cstdint>
#include "../../mcu/at32f421/include/board_at32f421_common.hpp"

namespace infinity::esc::board {

    struct BoardInfo {
        const char* name        = "Remora v2";
        const char* family      = "AT32F421";
        uint32_t    pwm_freq_hz = 20000;  // placeholder
        uint16_t    deadtime_ns = 280;    // example tweak from v1
    };
    inline constexpr BoardInfo info{};

    /** PWM channel/timer mapping (same base as v1 unless changed). */
    struct PwmMap {
        int  tim_pwm        = 1;  // TIM1
        int  ch_u           = 1;
        int  ch_v           = 2;
        int  ch_w           = 3;
        bool complementary  = true;
    };
    inline constexpr PwmMap pwm_map{};

    /** ADC raw channel indices. */
    struct AdcMap {
        uint8_t ia   = 0;
        uint8_t ib   = 1;
        uint8_t vbus = 2;
        uint8_t temp = 3;
    };
    inline constexpr AdcMap adc_map{};

    /** UART configuration for eCom/telemetry. */
    struct UartMap {
        int       uart_index = 2;       // USART2 (placeholder)
        uint32_t  baud       = 115200;  // placeholder
    };
    inline constexpr UartMap uart_map{};

    /** Fault/BKIN presence. */
    struct FaultPins {
        bool bkin_available = true;
    };
    inline constexpr FaultPins fault_pins{};

    inline void init_board() {
        // Keep empty; rely on MCU-common weak SystemInit().
    }

} // namespace infinity::esc::board
