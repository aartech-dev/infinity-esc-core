// tests/board_init_test.cpp
// Purpose: Verify that board_init() triggers HAL bring-up on host builds.
// This test is host-only and does not require MCU hardware.

#include <cassert>
#include <cstddef>

#include "boards/board_common.hpp"               // board_init(), board_name(), mcu_family()
#include <infinity_esc_core/hal_stm32.hpp>       // hal::g_init_called

int main() {
    using namespace infinity_esc_core;

    // Pre-conditions
    hal::g_init_called = false;

    // Call board-level init (should route to HAL on host builds)
    board::board_init();

    // Verify that HAL init path was exercised
    assert(hal::g_init_called && "HAL init was not called by board_init()");

    // Extra smoke checks for metadata helpers
    const char* bn = board::board_name();
    const char* mf = board::mcu_family();
    assert(bn != nullptr && bn[0] != '\0');
    assert(mf != nullptr && mf[0] != '\0');

    return 0;
}
