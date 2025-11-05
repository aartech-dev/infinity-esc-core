// tests/test_flash_clamp.cpp
// Purpose: Safe-flash mode must clamp outputs during update and release afterwards.
// Style: Standalone host test. Auto-gating with __has_include.

#include <cassert>

#if defined(__has_include)
  #if __has_include(<inf_esc_core/hal/output_clamp.hpp>) && __has_include(<inf_esc_core/bootloader/update_flow.hpp>)
    #define INF_ESC_HAVE_CLAMP 1
    #include <inf_esc_core/hal/output_clamp.hpp>
    #include <inf_esc_core/bootloader/update_flow.hpp>
  #endif
#endif

#ifndef INF_ESC_HAVE_CLAMP
int main() { return 0; }
#else
using namespace inf_esc_core;

int main() {
    // Precondition: not clamped.
    assert(!hal::is_output_clamped());

    // Enter update -> must clamp.
    boot::begin_update();
    assert(hal::is_output_clamped());

    // Exit update -> must release clamp.
    boot::end_update();
    assert(!hal::is_output_clamped());

    return 0;
}
#endif
