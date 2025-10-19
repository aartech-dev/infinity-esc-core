#pragma once
/**
 * @file hal_stm32.hpp
 * @brief STM32G4 HAL interface (ADC sync + DMA + timing stubs).
 *
 * This header updates the legacy HAL stub to support synchronized
 * ADC acquisition with DMA and introduces AdcSample structure.
 * It keeps compatibility with the existing free-function design.
 */

#include <cstdint>
#include <cstddef>

namespace infinity::esc::hal {

// -----------------------------------------------------------------------------
// ADC sample structure (scaled + raw)
// -----------------------------------------------------------------------------
struct AdcSample {
  float i_a = 0.0f;      ///< Phase A current [A]
  float i_b = 0.0f;      ///< Phase B current [A]
  float v_bus = 0.0f;    ///< DC-bus voltage [V]
  float temp_c = 0.0f;   ///< Board temperature [°C]

  uint16_t raw_i_a  = 0; ///< Raw ADC value (IA)
  uint16_t raw_i_b  = 0; ///< Raw ADC value (IB)
  uint16_t raw_vbus = 0; ///< Raw ADC value (VBUS)
  uint16_t raw_temp = 0; ///< Raw ADC value (TEMP)
};

// -----------------------------------------------------------------------------
// Platform initialization and timing
// -----------------------------------------------------------------------------
/** Initialize system clocks and basic peripherals (stub for host builds). */
void init();

/** Return monotonic microseconds since start. */
uint64_t get_time_us();

/** Busy-wait delay in microseconds (MCU) or std::this_thread::sleep_for (host). */
void delay_us(uint32_t usec);

// -----------------------------------------------------------------------------
// ADC synchronized capture (TIM1 trigger + DMA)
// -----------------------------------------------------------------------------
/** Configure synchronized ADC capture using TIM1 trigger. */
void adc_init_sync();

/** Start ADC conversions (DMA circular mode). */
void adc_start();

/** Stop ADC conversions safely. */
void adc_stop();

/** Read latest captured sample (scaled + raw). */
void adc_read_latest(AdcSample& out);

// -----------------------------------------------------------------------------
// PWM output interface (placeholder until SVPWM stage)
// -----------------------------------------------------------------------------
/** Write normalized phase duties (−1..+1). */
void write_pwm(float a, float b, float c);

} // namespace infinity::esc::hal
