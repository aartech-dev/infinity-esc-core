#pragma once
/**
 * @file board_stm32h7_m4_dual.hpp
 * @brief Dual-core (H7 + M4) ESC profile for Infinity-ESC Pro boards.
 */

#include "board_common.hpp"

namespace infinity::esc::board::stm32h7 {

  struct PinConfig {
    static constexpr uint8_t PWM_U = 0;
    static constexpr uint8_t PWM_V = 1;
    static constexpr uint8_t PWM_W = 2;

    static constexpr uint8_t ADC_IU = 0;
    static constexpr uint8_t ADC_IV = 1;
    static constexpr uint8_t ADC_IW = 2;

    static constexpr uint8_t ADC_VBUS = 3;
    static constexpr uint8_t ADC_TEMP = 4;

    static constexpr uint8_t UART_TX = 8;
    static constexpr uint8_t UART_RX = 9;
    static constexpr uint8_t BLE_SPI_CS = 10;
    static constexpr uint8_t IMU_SPI_CS = 11;
  };

  struct BoardLimits {
    static constexpr float OVER_VOLTAGE = 30.0f;
    static constexpr float UNDER_VOLTAGE = 7.5f;
    static constexpr float OVER_TEMP = 110.0f;
    static constexpr float OVER_CURRENT = 70.0f;
  };

} // namespace infinity::esc::board::stm32h7
