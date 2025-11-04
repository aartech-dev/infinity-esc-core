#pragma once
/**
 * @file board_current_sense_defaults.hpp
 * @brief Default current-sense configuration for Remora ESC (AT32F421).
 *
 * This header provides reference shunt and gain settings for INA/ADC
 * front-ends. Boards may override these defaults via their local config.
 */

#include <inf_esc_core/current_sense.hpp>

namespace inf_esc_core::board::remora {
/** Optional helpers/constants here... */
}

// Exposed board hook for core:
inline inf_esc_core::CurrentSenseConfig board_default_current_sense() {
    inf_esc_core::CurrentSenseConfig cfg{};
    cfg.vref           = 3.3f;
    cfg.adc_bits       = 12;
    cfg.r_shunt_ohm    = 0.0010f;
    cfg.gain           = 20.0f;
    cfg.mid_counts     = 2048;
    cfg.abs_i_max_A    = 200.0f;
    cfg.calib_samples  = 512;
    cfg.calib_delay_us = 50;
    return cfg;
}