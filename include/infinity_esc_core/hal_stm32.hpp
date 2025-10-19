#pragma once
/**
 * @file hal_stm32.hpp
 * @brief Minimal MCU-level HAL facade for Infinity-ESC Core (name kept for compatibility).
 *
 * Provides:
 *  - init()                 : platform/board init hook
 *  - get_time_us()          : monotonic microseconds since boot
 *  - delay_us()             : coarse delay (host stub / MCU sleep)
 *  - uart()/adc()/pwm()     : global accessors to driver instances
 *  - set_uart/set_adc/set_pwm: optional injection for tests
 *
 * The filename is kept as 'hal_stm32.hpp' to match existing includes in the project.
 */

#include <cstdint>
#include "infinity_esc_core/drivers.hpp"

namespace infinity::esc::hal {

  // Initialize low-level HAL (clock, GPIO, DMA/IRQ, drivers). Return true on success.
  bool init();

  // Monotonic microseconds since boot (stubbed on host).
  uint32_t get_time_us();

  // Coarse delay in microseconds (host stub uses sleep; MCU uses busy-wait/timer).
  void delay_us(uint32_t usec);

  // Accessors to shared driver singletons (non-owning pointers).
  drv::UartDriver* uart();
  drv::AdcDriver*  adc();
  drv::PwmDriver*  pwm();

  // Optional setters (for tests or custom wiring).
  void set_uart(drv::UartDriver* u);
  void set_adc (drv::AdcDriver* a);
  void set_pwm (drv::PwmDriver* p);

} // namespace infinity::esc::hal
