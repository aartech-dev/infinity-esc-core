/**
* @file current_sense_defaults.cpp
 * @brief Generic default current-sense configuration with optional board hook.
 *
 * This translation unit must not depend on any vendor/board-specific paths.
 * Boards can expose their own defaults by:
 *   1) adding their common include dir to target include dirs, and
 *   2) defining INF_ESC_BOARD_HAS_CS_DEFAULTS=1 in the overlay,
 *   3) providing a header "board_current_sense_defaults.hpp" that declares:
 *        inf_esc_core::CurrentSenseConfig board_default_current_sense();
 */

#include "../../include/inf_esc_core/hw/current_sense_defaults.hpp"

// Optional board hook: provided by a board overlay via include-dirs + macro.
#if defined(INF_ESC_BOARD_HAS_CS_DEFAULTS)
  #if __has_include("board_current_sense_defaults.hpp")
    #include "board_current_sense_defaults.hpp"
  #else
    #undef INF_ESC_BOARD_HAS_CS_DEFAULTS
  #endif
#endif

namespace inf_esc_core {

const CurrentSenseConfig& default_current_sense() {
    static CurrentSenseConfig cfg = [] {
        CurrentSenseConfig c{};

#if defined(INF_ESC_BOARD_HAS_CS_DEFAULTS)
        // Delegate entirely to the board-provided defaults.
        c = board_default_current_sense();
#else
        // Generic, conservative defaults.
        c.vref           = 3.3f;
        c.adc_bits       = 12;
        c.r_shunt_ohm    = 0.0010f;
        c.gain           = 20.0f;
        // Midpoint for 12-bit; if adc_bits differs, the caller may override.
        c.mid_counts     = static_cast<std::uint16_t>((1u << (c.adc_bits - 1)) & 0x0FFFu);
        c.abs_i_max_A    = 150.0f;
        c.calib_samples  = 256;
        c.calib_delay_us = 50;
#endif

        return c;
    }();

    return cfg;
}

CurrentSenseConfig board_current_sense_defaults() {
    return default_current_sense();
}


} // namespace inf_esc_core
