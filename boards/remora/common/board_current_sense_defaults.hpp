#pragma once
/**
 * @file board_current_sense_defaults.hpp
 * @brief Default current-sense configuration for Remora ESC (AT32F421).
 *
 * This header provides reference shunt and gain settings for INA/ADC
 * front-ends. Boards may override these defaults via their local config.
 */

#include <infinity_esc_core/current_sense.hpp>

namespace infinity::esc::board::remora {

  /**
   * @brief Default current-sense calibration for Remora boards.
   * These values should be refined based on actual hardware measurement.
   */
  inline infinity_esc_core::CurrentSenseConfig default_current_sense() {
    infinity_esc_core::CurrentSenseConfig cfg{};
    cfg.vref          = 3.3f;
    cfg.adc_bits      = 12;
    cfg.r_shunt_ohm   = 0.0010f;   // 1 mΩ shunt resistor
    cfg.gain          = 20.0f;     // INA gain
    cfg.mid_counts    = 2048;      // 12-bit midpoint
    cfg.abs_i_max_A   = 200.0f;    // Max measurable current
    cfg.calib_samples = 512;
    cfg.calib_delay_us = 50;
    return cfg;
  }

} // namespace infinity::esc::board::remora
