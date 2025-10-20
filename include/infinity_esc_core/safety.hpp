#pragma once
/**
 * @file safety.hpp
 * @brief Centralized safety manager: limits, watchdogs, BKIN and fault latching.
 *
 * This module performs:
 *  - Over-/undervoltage checks
 *  - Overtemperature checks
 *  - ADC sanity guards (NaN/Inf/out-of-range)
 *  - BKIN (hardware break) latching hookup from HAL
 *  - Fault latching and explicit clear API
 *
 * It is designed to run at the fast control rate (e.g. FOC loop rate).
 * All thresholds have small hysteresis and simple debounce counters.
 */

#include <cstdint>
#include <cstddef>

namespace infinity_esc_core {

enum class Fault : uint16_t {
  None            = 0,
  OverVoltage     = 1 << 0,
  UnderVoltage    = 1 << 1,
  OverTemp        = 1 << 2,
  AdcInvalid      = 1 << 3,
  BkinTrip        = 1 << 4,
  GateFaultPin    = 1 << 5,
};

inline Fault operator|(Fault a, Fault b) {
  return static_cast<Fault>(static_cast<uint16_t>(a) | static_cast<uint16_t>(b));
}
inline Fault& operator|=(Fault& a, Fault b) { a = a | b; return a; }
inline bool any(Fault f) { return static_cast<uint16_t>(f) != 0; }

struct SafetyLimits {
  // DC link voltage [V]
  float vbus_over_hi   = 16.0f;  ///< Trip if vbus >= over_hi (debounced)
  float vbus_over_lo   = 15.5f;  ///< Reset point for overvoltage (hysteresis)
  float vbus_under_lo  = 6.0f;   ///< Trip if vbus <= under_lo
  float vbus_under_hi  = 6.5f;   ///< Reset point for undervoltage

  // Board temperature [°C]
  float temp_over_hi   = 95.0f;  ///< Trip if temp >= over_hi
  float temp_over_lo   = 85.0f;  ///< Reset point for temperature

  // ADC raw range guards (12-bit typical)
  uint16_t adc_min_raw = 1;      ///< Treat 0 as suspicious if not expected
  uint16_t adc_max_raw = 4094;   ///< 4095 may indicate rail

  // Debounce (number of consecutive samples to confirm)
  uint16_t n_debounce  = 8;
};

struct SafetyStatus {
  Fault   latched = Fault::None; ///< Sticky latched faults
  Fault   instant = Fault::None; ///< Instantaneous (pre-latch) this cycle
  bool    ok      = true;        ///< True if no latched faults
};

/// Initialize safety manager with limits (makes a copy).
void safety_init(const SafetyLimits& lims);

/// Run one safety tick using latest HAL readings (called every control step).
/// This reads hal::adc_read_latest(), gate_fault pin and BKIN latch.
SafetyStatus safety_update(float dt_s);

/// Clear all latched faults (keeps instantaneous until next update tick).
void safety_clear_latched();

/// Get the last computed status without updating.
SafetyStatus safety_last_status();

} // namespace infinity_esc_core
