#pragma once
#include <cstdint>
#include <cstddef>
#include <atomic>
#include "infinity_esc_core/hal_stm32.hpp"

namespace infinity_esc_core {

/**
 * CurrentSense: converts raw ADC counts for phase currents (Ia, Ib)
 * into physical amperes using configurable gains and offsets.
 *
 * Model:
 *   Vshunt = I * Rshunt
 *   Vsense = Gain * Vshunt + Vref_mid
 *   ADC    = Vsense / Vref * (2^N - 1)
 *
 * So:
 *   I = (ADC - offset_counts) * (Vref / (2^N - 1)) / (Gain * Rshunt)
 *
 * Supports runtime offset calibration and board-level defaults.
 */
struct CurrentSenseConfig {
  // ADC characteristics
  float vref = 3.3f;            // Vref used by ADC
  uint16_t adc_bits = 12;       // 10/12/16 etc.

  // Shunt and amplifier
  float r_shunt_ohm = 0.0010f;  // 1 mΩ default
  float gain = 20.0f;           // amplifier gain (INA / opamp)

  // Mid-supply reference (if currents are centered around mid)
  // If using true bipolar path (no mid-bias), set mid_counts = 0.
  uint16_t mid_counts = 2048;   // half-scale for 12-bit

  // Safety clamp for absurd readings
  float abs_i_max_A = 200.0f;

  // Offset auto-calibration at boot (zero current)
  uint16_t calib_samples = 512;
  uint32_t calib_delay_us = 50;
};

struct CurrentSample {
  float ia_A = 0.0f;
  float ib_A = 0.0f;
  // convenience: inferred ic current for balanced 3-phase
  float ic_A = 0.0f;
};

// Provide board defaults via weak symbol (board layer may override)
CurrentSenseConfig board_current_sense_defaults();

// Initialize sense with config (copied). Optionally run auto-calibration now.
void current_sense_init(const CurrentSenseConfig& cfg, bool run_auto_calib);

// Update offset calibration using ADC zero-current samples (blocking)
void current_sense_calibrate(uint16_t samples, uint32_t delay_us);

// Convert the latest ADC snapshot to physical currents (amperes)
CurrentSample current_sense_from_adc(const infinity::esc::hal::AdcSample& s);

// Access last-used config (by value)
CurrentSenseConfig current_sense_config();

} // namespace infinity_esc_core
