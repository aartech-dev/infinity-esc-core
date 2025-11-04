// tests/test_poweroff_brake.cpp
// Purpose: Optional power-off braking engages once on power-loss and clears on healthy boot.
// Style: Standalone host test. Auto-gating with __has_include.

#include <cassert>

#if defined(__has_include)
  #if __has_include(<inf_esc_core/safety/poweroff_brake.hpp>) && __has_include(<inf_esc_core/bootloader/boot_control.hpp>)
    #define INF_ESC_HAVE_BRAKE 1
    #include <inf_esc_core/safety/poweroff_brake.hpp>
    #include <inf_esc_core/bootloader/boot_control.hpp>
  #endif
#endif

#ifndef INF_ESC_HAVE_BRAKE
int main() { return 0; }
#else
using namespace inf_esc_core;

int main() {
    safety::set_poweroff_brake_enabled(true);
    assert(!safety::poweroff_brake_active());

    // Simulate power loss -> brake must engage.
    safety::signal_power_loss();
    assert(safety::poweroff_brake_active());

    // Next healthy boot clears the brake state.
    boot::mark_boot_ok();
    assert(!safety::poweroff_brake_active());

    return 0;
}
#endif
