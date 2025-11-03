#pragma once

// Example compile-time configuration for STM32 target
namespace infinity_esc::config {

  constexpr float PWM_FREQUENCY_HZ = 20000.0f;
  constexpr float CONTROL_PERIOD_S = 0.0001f;
  constexpr int   UART_BAUDRATE    = 115200;

} // namespace infinity_esc::config
