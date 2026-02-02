#pragma once
/**
 * Minimal MCU-level HAL facade used by the Core.
 * - Time/base services
 * - Accessors to shared UART/ADC/PWM drivers
 * No vendor headers here; implementations live under src/hal/.
 */

#include <cstdint>
#include <inf_esc_core/hw/drivers.hpp>

namespace inf_esc_core::hal {

// Monotonic time in microseconds since boot.
uint32_t get_time_us() noexcept;

// Busy-wait sleep for microseconds (host may simulate).
void delay_us(uint32_t us) noexcept;

// Accessors to shared driver instances (non-owning pointers).
drv::UartDriver* uart() noexcept;
drv::AdcDriver*  adc()  noexcept;
drv::PwmDriver*  pwm()  noexcept;

// Optional: set external driver instances (tests/special boards).
void set_uart(drv::UartDriver* u) noexcept;
void set_adc (drv::AdcDriver*  a) noexcept;
void set_pwm (drv::PwmDriver*  p) noexcept;

} // namespace inf_esc_core::hal
