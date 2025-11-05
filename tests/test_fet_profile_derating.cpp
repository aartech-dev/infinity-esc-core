// tests/test_fet_profile_derating.cpp
// Purpose: Ensure FET profiles affect default deadtime and/or thermal derating as intended.
// Style: Standalone host test. Auto-gating with __has_include.

#include <cassert>

#if defined(__has_include)
  #if __has_include(<inf_esc_core/board/fet_profiles.hpp>) && __has_include(<inf_esc_core/control/runtime_params.hpp>)
    #define INF_ESC_HAVE_FET 1
    #include <inf_esc_core/board/fet_profiles.hpp>
    #include <inf_esc_core/control/runtime_params.hpp>
  #endif
#endif

#ifndef INF_ESC_HAVE_FET
int main() { return 0; }
#else
using namespace inf_esc_core;

int main() {
    const auto stdp = control_defaults_for(FETProfile::STD);
    const auto lowp = control_defaults_for(FETProfile::LOWLOSS);
    const auto robp = control_defaults_for(FETProfile::ROBUST);

    // LOWLOSS tends to allow shorter or equal deadtime than STD/ROBUST.
    assert(lowp.deadtime_ns <= stdp.deadtime_ns);
    assert(lowp.deadtime_ns <= robp.deadtime_ns);

    // ROBUST may enforce stronger or equal derating than STD/LOWLOSS.
    assert(robp.thermal_derating_coeff >= stdp.thermal_derating_coeff);
    assert(robp.thermal_derating_coeff >= lowp.thermal_derating_coeff);

    // Sanity boundaries.
    assert(stdp.deadtime_ns > 0);
    assert(lowp.deadtime_ns > 0);
    assert(robp.deadtime_ns > 0);

    return 0;
}
#endif
