#pragma once
/**
 * @file board_stm32g431x.hpp
 * @brief Hardware mapping for STM32G431 ESC board (e.g. eCom style).
 */

#include "board_common.hpp"

namespace infinity::esc::board::stm32g4 {

  struct PinConfig {
    // PWM outputs (TIM1)
    static constexpr uint8_t PWM_U = 1;
    static constexpr uint8_t PWM_V = 2;
    static constexpr uint8_t PWM_W = 3;

    // ADC current sensors
    static constexpr uint8_t ADC_IU = 1;
    static constexpr uint8_t ADC_IV = 2;
    static constexpr uint8_t ADC_IW = 3;

    // Voltage and temperature channels
    static constexpr uint8_t ADC_VBUS = 4;
    static constexpr uint8_t ADC_TEMP = 5;

    // UART telemetry
    static constexpr uint8_t UART_TX = 9;
    static constexpr uint8_t UART_RX = 10;
  };

  struct BoardLimits {
    static constexpr float OVER_VOLTAGE = 26.0f;
    static constexpr float UNDER_VOLTAGE = 9.0f;
    static constexpr float OVER_TEMP = 100.0f;
    static constexpr float OVER_CURRENT = 55.0f;
  };

} // namespace infinity::esc::board::stm32g4
