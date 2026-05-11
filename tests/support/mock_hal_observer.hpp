#pragma once
/**
 * @file mock_hal_observer.hpp
 * @brief Test-side mock for the platform observer HAL ABI.
 *
 * Allows tests to push deterministic ObserverSample / ObserverConfig values
 * into the observer backend so the PLL / sector logic can be exercised
 * without a real MCU peripheral.
 *
 * [placeholder-version: mock_hal_observer.hpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/sensors/detail/api_platform_observer.hpp>

namespace inf_test::mock_hal_observer {

    using inf_esc_core::loop::inner::pipeline::motor::sensors::detail::ObserverConfig;
    using inf_esc_core::loop::inner::pipeline::motor::sensors::detail::ObserverSample;

    void reset() noexcept;
    void set_sample(const ObserverSample& s) noexcept;
    void set_config(const ObserverConfig& c) noexcept;

} // namespace inf_test::mock_hal_observer
