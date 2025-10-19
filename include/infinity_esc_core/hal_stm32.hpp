#pragma once
/**
 * @file hal_stm32.hpp
 * @brief STM32G4 HAL interface (ADC sync + PWM + BKIN + Gate driver + offsets + timing).
 *
 * Free-function HAL facade per project baseline.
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
/** Initialize system clocks and minimal peripherals (stub on host). */
void init();

/** Return monotonic microseconds since start. */
uint64_t get_time_us();

/** Busy-wait microsecond delay (MCU) or sleep (host). */
void delay_us(uint32_t usec);

// -----------------------------------------------------------------------------
// ADC synchronized capture (TIM1 trigger + DMA)
// -----------------------------------------------------------------------------
/** Configure synchronized ADC capture using TIM1 trigger. */
void adc_init_sync();
/** Start ADC conversions (DMA circular). */
void adc_start();
/** Stop ADC conversions safely. */
void adc_stop();
/** Read latest captured sample (scaled + raw). */
void adc_read_latest(AdcSample& out);

// --- Current sensor offset calibration ---------------------------------------
/**
 * Calibrate phase-current ADC offsets (IA/IB) while the inverter is idle.
 * Takes 'samples' frames with 'inter_sample_delay_us' microseconds between reads,
 * averages raw values and stores them internally for automatic subtraction.
 *
 * Preconditions:
 *  - PWM outputs must be disarmed (pwm_arm_outputs(false)).
 *  - No phase current should flow (idle state).
 *  - ADC must be initialized; function will temporarily start/stop ADC if needed.
 */
void adc_calibrate_offsets(uint16_t samples = 256, uint32_t inter_sample_delay_us = 50);

/** Optional manual override for offsets (raw ADC units). */
void adc_set_offsets_raw(uint16_t ia_raw, uint16_t ib_raw);

// -----------------------------------------------------------------------------
// PWM (TIM1 center-aligned 3-phase with deadtime) + BKIN
// -----------------------------------------------------------------------------
/** Initialize TIM1 PWM (does NOT arm MOE). */
void pwm_init(uint32_t pwm_freq_hz, uint16_t deadtime_ns);
/** Arm/disarm output stage (MOE). */
void pwm_arm_outputs(bool enable);
/** Write normalized phase duties [-1..+1] (low-level). */
void write_pwm(float a, float b, float c);

/** Configure BKIN fast-path (hardware kill). */
void pwm_config_bkin(bool enable, bool active_high);
/** True if BKIN fault latched. */
bool pwm_fault_latched();
/** Clear BKIN fault (does not re-arm). */
void pwm_fault_clear();

// -----------------------------------------------------------------------------
// Gate driver control (enable, sleep, fault, reset)
// -----------------------------------------------------------------------------
struct GatePolarity {
  bool en_active_high    = true;
  bool sleep_active_low  = true;   // 'true' => pin-low means sleep
  bool fault_active_low  = true;   // 'true' => pin-low means fault
  bool reset_active_low  = true;   // 'true' => low pulse resets
};

void gate_configure_polarity(const GatePolarity& p);
void gate_init();
void gate_enable(bool enable);
void gate_sleep(bool sleep);
void gate_reset_pulse(uint32_t low_time_us);
bool  gate_fault_active();

} // namespace infinity::esc::hal
