/**
 * @file mock_hal_sensors.cpp
 * @brief Implementation of the test-side platform hall sensors HAL mock.
 *
 * [placeholder-version: mock_hal_sensors.cpp v1]
 */

#include <support/mock_hal_sensors.hpp>

namespace {
    inf_esc_core::base::u8 g_sector = 0;
    inf_esc_core::base::u16 g_flags = 0;
}

namespace inf_test::mock_hal_sensors {

    void reset() noexcept {
        g_sector = 0;
        g_flags = 0;
    }

    void set_sector(inf_esc_core::base::u8 sector) noexcept {
        g_sector = sector;
    }

    void set_flags(inf_esc_core::base::u16 flags) noexcept {
        g_flags = flags;
    }

} // namespace inf_test::mock_hal_sensors

extern "C" {

void inf_esc_core_hal_sensors_init() noexcept {}

inf_esc_core::base::u8 inf_esc_core_hal_sensors_sector_0_5() noexcept {
    return g_sector;
}

inf_esc_core::base::u16 inf_esc_core_hal_sensors_flags() noexcept {
    return g_flags;
}

} // extern "C"
