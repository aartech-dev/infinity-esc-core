// tests/test_vector_remap_after_reset.cpp
// Purpose: Verify that the active slot (and thus vector base mapping) remains
// stable across a warm reset sequence on host builds.
//
// Rationale: On host, boot::state is kept in a static stub. A "warm reset"
// equates to re-reading the state and ensuring the slot base does not change
// when there is no pending rollback request.

#include <cassert>
#include <cstdint>
#include <inf_esc_core/bootloader/boot_control.hpp>
#include <inf_esc_core/bootloader/flash_layout.hpp>

int main() {
    using namespace inf_esc_core;

    // Read the current slot and compute its base address.
    const auto before_slot = boot::active_slot();
    const auto before_base = flash::slot_base(before_slot);

    // Mark boot OK (should not flip slots) and emulate a warm reset by
    // re-accessing the state via the same API.
    boot::mark_boot_ok();

    const auto after_slot = boot::active_slot();
    const auto after_base = flash::slot_base(after_slot);

    // Assertions: slot and computed vector base must persist.
    assert(after_slot == before_slot && "Warm reset changed active slot unexpectedly");
    assert(after_base == before_base && "Warm reset changed vector base unexpectedly");

    return 0;
}
