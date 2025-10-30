/**
 * @file current_sense_defaults.cpp
 * @brief Default current-sense parameters with optional board-specific hooks.
 */

#include "infinity_esc_core/current_sense_defaults.hpp"

// Prefer board-provided constants when available (non-fatal if absent).
#if __has_include("boards/remora/common/board_current_sense_defaults.hpp")
  #include "boards/remora/common/board_current_sense_defaults.hpp"
  #define INFINITY_ESC_HAVE_BOARD_CS_DEFAULTS 1
#else
  #define INFINITY_ESC_HAVE_BOARD_CS_DEFAULTS 0
#endif

namespace infinity_esc_core {

const CurrentSenseConfig& default_current_sense() {
  // Construct once; return as const ref.
  static CurrentSenseConfig cfg = [] {
    CurrentSenseConfig c{};

#if INFINITY_ESC_HAVE_BOARD_CS_DEFAULTS
    // If the board header exposes constants/macros, use them.
    // These names follow the Remora example; harmless if missing.
    #ifdef REMORA_ADC_VREF
      c.vref = static_cast<float>(REMORA_ADC_VREF);
    #else
      c.vref = 3.3f;
    #endif

    #ifdef REMORA_ADC_BITS
      c.adc_bits = static_cast<unsigned>(REMORA_ADC_BITS);
    #else
      c.adc_bits = 12;
    #endif

    #ifdef REMORA_SHUNT_OHMS
      c.r_shunt_ohm = static_cast<float>(REMORA_SHUNT_OHMS);
    #else
      c.r_shunt_ohm = 0.0010f;
    #endif

    #ifdef REMORA_AMP_GAIN
      c.gain = static_cast<float>(REMORA_AMP_GAIN);
    #else
      c.gain = 20.0f;
    #endif

    #ifdef REMORA_ADC_MID
      c.mid_counts = static_cast<std::uint16_t>(REMORA_ADC_MID);
    #else
      c.mid_counts = static_cast<std::uint16_t>((1u << (c.adc_bits - 1)) & 0x0FFFu);
    #endif

    #ifdef REMORA_ABS_I_MAX_A
      c.abs_i_max_A = static_cast<float>(REMORA_ABS_I_MAX_A);
    #else
      c.abs_i_max_A = 150.0f;
    #endif

    #ifdef REMORA_CALIB_SAMPLES
      c.calib_samples = static_cast<unsigned>(REMORA_CALIB_SAMPLES);
    #else
      c.calib_samples = 256;
    #endif

    #ifdef REMORA_CALIB_DELAY_US
      c.calib_delay_us = static_cast<unsigned>(REMORA_CALIB_DELAY_US);
    #else
      c.calib_delay_us = 50;
    #endif

#else
    // Generic, conservative defaults.
    c.vref           = 3.3f;
    c.adc_bits       = 12;
    c.r_shunt_ohm    = 0.0010f;
    c.gain           = 20.0f;
    c.mid_counts     = static_cast<std::uint16_t>((1u << (c.adc_bits - 1)) & 0x0FFFu);
    c.abs_i_max_A    = 150.0f;
    c.calib_samples  = 256;
    c.calib_delay_us = 50;
#endif

    return c;
  }();

  return cfg;
}

} // namespace infinity_esc_core
