#pragma once
/**
 * @file board_remora.hpp
 * @brief Remora ESC board mapping (AT32F421 family).
 *
 * Values are placeholders; adjust to the real schematic.
 */

#include <cstdint>

namespace infinity::esc::board {

  struct BoardInfo {
    const char* name   = "Remora ESC";
    const char* family = "at32f4x1";
    uint32_t pwm_freq_hz = 20000;
    uint16_t deadtime_ns = 300;
  };

  inline constexpr BoardInfo info{};

  // PWM mapping (example: TIM1 CH1/2/3 complementary)
  struct PwmMap {
    int tim_pwm = 1;
    int ch_u = 1, ch_v = 2, ch_w = 3;
    bool complementary = true;
  };
  inline constexpr PwmMap pwm_map{};

  // ADC channel mapping (raw indices)
  struct AdcMap {
    uint8_t ia = 0;
    uint8_t ib = 1;
    uint8_t vbus = 2;
    uint8_t temp = 3;
  };
  inline constexpr AdcMap adc_map{};

  // UART for eCom
  struct UartMap {
    int uart_index = 2;     // USART2
    uint32_t baud  = 115200;
  };
  inline constexpr UartMap uart_map{};

  // Fault pins
  struct FaultPins {
    bool bkin_available = true;
  };
  inline constexpr FaultPins fault_pins{};

  inline void init_board() {}

} // namespace infinity::esc::board
