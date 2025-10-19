#pragma once
#include <cstdint>
#include <atomic>
#include "infinity_esc_core/hal_stm32.hpp"

namespace infinity_esc_core {

  struct CurrentSenseConfig {
    float    vref = 3.3f;
    uint16_t adc_bits = 12;
    float    r_shunt_ohm = 0.0010f;
    float    gain = 20.0f;
    uint16_t mid_counts = 2048;
    float    abs_i_max_A = 200.0f;
    uint16_t calib_samples = 512;
    uint32_t calib_delay_us = 50;
  };

  struct CurrentSample {
    float ia_A = 0.0f;
    float ib_A = 0.0f;
    float ic_A = 0.0f;
  };

  CurrentSenseConfig board_current_sense_defaults();

  void current_sense_init(const CurrentSenseConfig& cfg, bool run_auto_calib);
  void current_sense_calibrate(uint16_t samples, uint32_t delay_us);
  CurrentSample current_sense_from_adc(const infinity::esc::hal::AdcSample& s);
  CurrentSenseConfig current_sense_config();

} // namespace infinity_esc_core
