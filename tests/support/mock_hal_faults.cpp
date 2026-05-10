/**
 * @file mock_hal_faults.cpp
 * @brief Implementation of the test-side platform faults HAL mock.
 *
 * Linked into every test executable via the inf_esc_core_test_support
 * object library so the rev_1 link-pin in safety_detectors and any direct
 * fault-pin reads resolve cleanly without a real board.
 *
 * [placeholder-version: mock_hal_faults.cpp v1]
 */

#include <support/mock_hal_faults.hpp>

namespace {
    inf_esc_core::base::u8 g_bkin_latched = 0;
    inf_esc_core::base::u8 g_gate_active = 0;
}

namespace inf_test::mock_hal {

    void set_bkin_latched(inf_esc_core::base::u8 value) noexcept {
        g_bkin_latched = value;
    }

    void set_gate_active(inf_esc_core::base::u8 value) noexcept {
        g_gate_active = value;
    }

    void reset_all() noexcept {
        g_bkin_latched = 0;
        g_gate_active = 0;
    }

} // namespace inf_test::mock_hal

extern "C" {

void inf_esc_core_hal_faults_api_rev_1() noexcept {}

inf_esc_core::base::u8 inf_esc_core_hal_fault_bkin_latched() noexcept {
    return g_bkin_latched;
}

inf_esc_core::base::u8 inf_esc_core_hal_fault_gate_active() noexcept {
    return g_gate_active;
}

} // extern "C"
