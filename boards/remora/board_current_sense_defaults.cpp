#include "infinity_esc_core/current_sense.hpp"

namespace infinity_esc_core {

  CurrentSenseConfig board_current_sense_defaults() {
    CurrentSenseConfig c{};
    c.vref      = 3.3f;
    c.adc_bits  = 12;
    c.r_shunt_ohm = 0.0010f;   // 1 mΩ
    c.gain        = 20.0f;     // INA gain
    c.mid_counts  = 2048;      // 12-bit mid-point
    c.abs_i_max_A = 200.0f;
    c.calib_samples  = 512;
    c.calib_delay_us = 50;
    return c;
  }

} // namespace infinity_esc_core
