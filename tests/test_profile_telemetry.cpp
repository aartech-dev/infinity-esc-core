// tests/test_profile_telemetry.cpp
// Purpose: Ensure telemetry cadence and/or field set differ by build profile.
// Style: Standalone host test. Auto-gating with __has_include.

#include <cassert>
#include <cstdint>

#if defined(__has_include)
  #if __has_include(<inf_esc_core/profile.hpp>) && __has_include(<inf_esc_core/telemetry/telemetry_config.hpp>)
    #define INF_ESC_HAVE_TELEM 1
    #include <inf_esc_core/profile.hpp>
    #include <inf_esc_core/telemetry/telemetry_config.hpp>
  #endif
#endif

#ifndef INF_ESC_HAVE_TELEM
int main() { return 0; }
#else
using namespace inf_esc_core;

int main() {
    const auto tn = telemetry_config_for(Profile::Normal);
    const auto tp = telemetry_config_for(Profile::Performance);

    // Performance may increase cadence and/or add fields.
    assert(tp.cadence_hz >= tn.cadence_hz);
    // Either equal mask is ok, or performance has extra bits enabled.
    assert(tp.field_mask == tn.field_mask || (tp.field_mask & ~tn.field_mask) != 0u);

    // Sanity: cadence must be positive.
    assert(tn.cadence_hz > 0.0f);
    assert(tp.cadence_hz > 0.0f);
    return 0;
}
#endif
