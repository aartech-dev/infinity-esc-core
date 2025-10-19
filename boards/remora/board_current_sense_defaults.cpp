/**
* @file board_current_sense_defaults.cpp
 * @brief Remora board override for current sense defaults.
 *
 * Fill in realistic values once the schematic values are confirmed.
 * These placeholders are safe but should be tuned (Rshunt, gain, bias).
 */

#include "infinity_esc_core/current_sense.hpp"

namespace infinity_esc_core {

  CurrentSenseConfig board_current_sense_defaults() {
    CurrentSenseConfig c{};
    // --- ADC characteristics ---
    c.vref      = 3.3f;
    c.adc_bits  = 12;

    // --- Sense front-end (PLACEHOLDERS: adjust to Remora actuals) ---
    c.r_shunt_ohm = 0.0010f;  // 1 mΩ shunt
    c.gain        = 20.0f;    // INA gain
    c.mid_counts  = 2048;     // mid-bias around half-scale for 12-bit

    // --- Safety clamp ---
    c.abs_i_max_A = 200.0f;

    // --- Auto-offset calibration ---
    c.calib_samples     = 512;
    c.calib_delay_us    = 50;

    return c;
  }

} // namespace infinity_esc_core
