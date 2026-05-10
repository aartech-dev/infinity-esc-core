#pragma once
/**
 * @file mock_hal_faults.hpp
 * @brief Test-side mock for the platform faults HAL ABI.
 *
 * Provides controllable values for inf_esc_core_hal_fault_bkin_latched and
 * inf_esc_core_hal_fault_gate_active so tests that link safety_detectors
 * can exercise the trip paths deterministically. The rev_1 symbol is
 * defined as a noexcept no-op exactly as a real board would.
 *
 * Usage:
 *   #include <support/mock_hal_faults.hpp>
 *   inf_test::mock_hal::set_bkin_latched(1);
 *   inf_test::mock_hal::set_gate_active(0);
 *
 * [placeholder-version: mock_hal_faults.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_test::mock_hal {

    void set_bkin_latched(inf_esc_core::base::u8 value) noexcept;
    void set_gate_active(inf_esc_core::base::u8 value) noexcept;
    void reset_all() noexcept;

} // namespace inf_test::mock_hal
