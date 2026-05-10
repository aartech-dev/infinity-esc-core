#pragma once
/**
 * @file mock_hal_sensors.hpp
 * @brief Test-side mock for the platform hall sensors HAL ABI.
 *
 * [placeholder-version: mock_hal_sensors.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_test::mock_hal_sensors {

    void reset() noexcept;
    void set_sector(inf_esc_core::base::u8 sector) noexcept;
    void set_flags(inf_esc_core::base::u16 flags) noexcept;

} // namespace inf_test::mock_hal_sensors
