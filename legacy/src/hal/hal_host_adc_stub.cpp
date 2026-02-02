// Host-only ADC stub to satisfy core expectations during host/CI builds.
// Keep it minimal to avoid duplicate symbols with MCU/vendor HALs.
// Comments in English per project rules.

#include "../../include/inf_esc_core/hal/hal_stm32.hpp"

namespace inf_esc_core::hal {

// Provide only adc_read_latest() for tests like test_adc_watchdog.
// Do NOT add PWM or fault helpers here; hal_compat_shim already covers those.

void adc_read_latest(AdcSample& out) {
    AdcSample s{};
    // Deterministic mid-scale raw values to simulate "in-range" readings.
    s.raw_i_a = 2048;  // 12-bit midpoint
    s.raw_i_b = 2048;
    s.raw_vbus = 2000;
    s.raw_temp = 1500;

    // Derived, human-friendly fields for convenience (not mandatory).
    s.v_bus  = 12.0f;
    s.temp_c = 35.0f;

    out = s;
}

} // namespace inf_esc_core::hal
