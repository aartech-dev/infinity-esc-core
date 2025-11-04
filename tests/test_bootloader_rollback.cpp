// tests/test_bootloader_rollback.cpp
// Purpose: Ensure rollback does not loop around a timeout boundary.
// The host stub lets us model a single failure-triggered slot switch,
// followed by a successful boot confirmation that must not flip back.

#include <cassert>
#include <cstdint>
#include <inf_esc_core/bootloader/boot_control.hpp>
#include <inf_esc_core/bootloader/flash_layout.hpp>

int main() {
    using namespace inf_esc_core;

    // Start: capture current slot.
    const auto s0 = boot::active_slot();

    // Request rollback after a "failed" boot -> must switch exactly once.
    boot::mark_boot_fail_and_request_rollback();
    const auto s1 = boot::active_slot();
    assert(s1 != s0 && "Rollback request did not switch to the other slot");

    // Next boot is healthy -> mark OK. This must 'seal' the switch (no flip back).
    boot::mark_boot_ok();
    const auto s2 = boot::active_slot();
    assert(s2 == s1 && "Healthy boot should not trigger another slot switch");

    // If we explicitly request another rollback, it may switch again (single step).
    boot::mark_boot_fail_and_request_rollback();
    const auto s3 = boot::active_slot();
    assert(s3 != s2 && "Subsequent rollback request should switch once again");

    return 0;
}
