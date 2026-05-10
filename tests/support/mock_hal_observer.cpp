/**
 * @file mock_hal_observer.cpp
 * @brief Implementation of the test-side platform observer HAL mock.
 *
 * [placeholder-version: mock_hal_observer.cpp v1]
 */

#include <support/mock_hal_observer.hpp>

namespace obs_detail = inf_esc_core::loop::inner::pipeline::motor::sensors::detail;

namespace {
    obs_detail::ObserverConfig g_cfg{};
    obs_detail::ObserverSample g_sample{};
}

namespace inf_test::mock_hal_observer {

    void reset() noexcept {
        g_cfg = obs_detail::ObserverConfig{};
        g_sample = obs_detail::ObserverSample{};
    }

    void set_sample(const obs_detail::ObserverSample& s) noexcept {
        g_sample = s;
    }

    void set_config(const obs_detail::ObserverConfig& c) noexcept {
        g_cfg = c;
    }

} // namespace inf_test::mock_hal_observer

extern "C" {

void inf_esc_core_hal_observer_api_rev_1() noexcept {}

void inf_esc_core_hal_observer_init() noexcept {}

void inf_esc_core_hal_observer_get_config(obs_detail::ObserverConfig* out) noexcept {
    if (out) {
        *out = g_cfg;
    }
}

void inf_esc_core_hal_observer_sample(obs_detail::ObserverSample* out) noexcept {
    if (out) {
        *out = g_sample;
    }
}

} // extern "C"
