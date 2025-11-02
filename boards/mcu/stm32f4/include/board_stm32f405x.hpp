#pragma once
/**
 * @file board_stm32f405x.hpp
 * @brief Hardware mapping for Infinity ESC using STM32F405 MCU.
 */

#include "board_common.hpp"

namespace infinity::esc::board::stm32f4 {

  struct PinConfig {
    static constexpr uint8_t PWM_U = 0;
    static constexpr uint8_t PWM_V = 1;
    static constexpr uint8_t PWM_W = 2;

    static constexpr uint8_t ADC_IU = 0;
    static constexpr uint8_t ADC_IV = 1;
    static constexpr uint8_t ADC_IW = 2;

    static constexpr uint8_t ADC_VBUS = 3;
    static constexpr uint8_t ADC_TEMP = 4;

    static constexpr uint8_t UART_TX = 6;
    static constexpr uint8_t UART_RX = 7;
  };

  struct BoardLimits {
    static constexpr float OVER_VOLTAGE = 28.0f;
    static constexpr float UNDER_VOLTAGE = 8.0f;
    static constexpr float OVER_TEMP = 105.0f;
    static constexpr float OVER_CURRENT = 60.0f;
  };

} // namespace infinity::esc::board::stm32f4
