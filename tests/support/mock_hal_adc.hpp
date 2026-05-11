#pragma once
/**
 * @file mock_hal_adc.hpp
 * @brief Test-side mock for the platform ADC input HAL ABI.
 *
 * Allows tests to push deterministic vbus / itotal / tmos values into the
 * ADC input backend without a real MCU peripheral.
 *
 * [placeholder-version: mock_hal_adc.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/common/adc/input/api_adc_input.hpp>

namespace inf_test::mock_hal_adc {

    void reset() noexcept;
    void set_vbus_raw(inf_esc_core::base::u16 raw) noexcept;
    void set_itotal_raw(inf_esc_core::base::u16 raw) noexcept;
    void set_tmos_raw(inf_esc_core::base::u16 raw) noexcept;
    void set_flags(inf_esc_core::base::u16 flags) noexcept;
    inf_esc_core::base::u32 init_call_count() noexcept;

} // namespace inf_test::mock_hal_adc
