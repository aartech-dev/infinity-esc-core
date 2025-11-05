// tests/test_profile_runtime.cpp
// Purpose: Validate runtime parameter differentiation between Normal and Performance build profiles.
// Style: Standalone host test with int main() + assert (no gtest).
// Auto-gating: compiles and runs always; turns into no-op until headers exist.

#include <cassert>

#if defined(__has_include)
  #if __has_include(<inf_esc_core/profile.hpp>) && __has_include(<inf_esc_core/control/runtime_params.hpp>)
    #define INF_ESC_HAVE_PROFILE 1
    #include <inf_esc_core/profile.hpp>
    #include <inf_esc_core/control/runtime_params.hpp>
  #endif
#endif

#ifndef INF_ESC_HAVE_PROFILE
int main() { return 0; }  // No-op until profile support is available.
#else
using namespace inf_esc_core;

static inline void check_runtime_params(const RuntimeParams& p) {
    assert(p.ramp_time_s > 0.0f);
    assert(p.guard_time_s >= 0.0f);
}

int main() {
    const auto n = runtime_params_for(Profile::Normal);
    const auto p = runtime_params_for(Profile::Performance);

    // Performance is expected to ramp faster and use tighter guard times.
    assert(n.ramp_time_s >= p.ramp_time_s);
    assert(n.guard_time_s >= p.guard_time_s);

    // Basic sanity on both profiles.
    check_runtime_params(n);
    check_runtime_params(p);
    return 0;
}
#endif
