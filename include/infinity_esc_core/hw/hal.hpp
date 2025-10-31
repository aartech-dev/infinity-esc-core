#pragma once
/**
 * @file hal.hpp
 * @brief Minimal MCU-level HAL facade for Infinity-ESC Core.
 *
 * This header provides a thin, platform-agnostic facade used by the core:
 *  - time (microseconds)
 *  - access to UART/ADC/PWM drivers
 *  - simple init hook
 *
 * Board-specific code should implement the functions declared here.
 */

#include <cstdint>
#include "infinity_esc_core/hw/drivers.hpp"

namespace infinity_esc_core::hal {

  /** Initialize low-level HAL (clock, GPIO, drivers). Return true on success. */
  bool init();

  /** Monotonic time in microseconds since boot. */
  uint32_t get_time_us();

  /** Accessors to shared driver instances (non-owning pointers). */
  drv::UartDriver* uart();
  drv::AdcDriver*  adc();
  drv::PwmDriver*  pwm();

  /** Optional: set external driver instances (for tests or special boards). */
  void set_uart(drv::UartDriver* u);
  void set_adc(drv::AdcDriver* a);
  void set_pwm(drv::PwmDriver* p);

} // namespace infinity::esc::hal
