#pragma once
/**
 * @file hal_stm32.hpp
 * @brief Hardware abstraction layer stub for STM32-style MCUs.
 *
 * This layer hides all vendor-specific HAL calls behind a simple, portable API.
 * Implementation is non-functional until mapped to actual MCU registers.
 */

#include <cstdint>

namespace infinity::esc::hal {

/** Initialize peripherals (ADC, PWM, UART, timers). */
void init();

/** Read an ADC channel value (normalized to 0.0–1.0). */
float read_adc(uint8_t channel);

/** Write PWM duty (0.0–1.0). Channel index matches phase output. */
void write_pwm(uint8_t channel, float duty);

/** Return system time in microseconds (for control loops). */
uint32_t get_time_us();

/** Delay execution for given microseconds (busy-wait or timer-based). */
void delay_us(uint32_t usec);

}  // namespace infinity::esc::hal
