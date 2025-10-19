#pragma once
/**
 * @file hal_stm32.hpp
 * @brief Minimal HAL functions used by the core and driver facades.
 *
 * NOTE: This matches the existing project pattern where HAL is a free-function
 * facade (not a class) under namespace infinity::esc::hal.
 */

#include <cstdint>

namespace infinity::esc::hal {

  /** Initialize a platform (clock, GPIO, ADC, PWM, UART). Stub for host builds. */
  void init();

  /** Read an ADC channel as float volts (stub returns 0.0f). */
  float read_adc(uint8_t channel);

  /** Write PWM duty to a given channel (0..1). */
  void write_pwm(uint8_t channel, float duty);

  /** Monotonic microseconds since start. */
  uint32_t get_time_us();

  /** Busy/wait sleep for microseconds (host uses std::this_thread::sleep_for). */
  void delay_us(uint32_t usec);

} // namespace infinity::esc::hal
