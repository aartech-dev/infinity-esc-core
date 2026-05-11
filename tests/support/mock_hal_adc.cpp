/**
 * @file mock_hal_adc.cpp
 * @brief Implementation of the test-side platform ADC HAL mock.
 *
 * Provides controllable raw vbus / itotal / tmos values for the ADC input
 * backend's HAL surface and pins the rev_1 symbol so the production rev
 * gate resolves at link time.
 *
 * [placeholder-version: mock_hal_adc.cpp v1]
 */

#include <support/mock_hal_adc.hpp>

namespace {
    inf_esc_core::base::u16 g_vbus_raw = 0;
    inf_esc_core::base::u16 g_itotal_raw = 0;
    inf_esc_core::base::u16 g_tmos_raw = 0;
    inf_esc_core::base::u16 g_flags = 0;
    inf_esc_core::base::u32 g_init_calls = 0;
}

namespace inf_test::mock_hal_adc {

    void reset() noexcept {
        g_vbus_raw = 0;
        g_itotal_raw = 0;
        g_tmos_raw = 0;
        g_flags = 0;
        g_init_calls = 0;
    }

    void set_vbus_raw(inf_esc_core::base::u16 raw) noexcept {
        g_vbus_raw = raw;
    }

    void set_itotal_raw(inf_esc_core::base::u16 raw) noexcept {
        g_itotal_raw = raw;
    }

    void set_tmos_raw(inf_esc_core::base::u16 raw) noexcept {
        g_tmos_raw = raw;
    }

    void set_flags(inf_esc_core::base::u16 flags) noexcept {
        g_flags = flags;
    }

    inf_esc_core::base::u32 init_call_count() noexcept {
        return g_init_calls;
    }

} // namespace inf_test::mock_hal_adc

extern "C" {

void inf_esc_core_hal_adc_api_rev_1() noexcept {}

void inf_esc_core_hal_adc_init() noexcept {
    ++g_init_calls;
}

void inf_esc_core_hal_adc_make_snapshot(
    inf_esc_core::loop::common::adc::input::api::AdcInputSnapshot* out) noexcept
{
    if (out == nullptr) {
        return;
    }
    out->vbus_raw   = g_vbus_raw;
    out->itotal_raw = g_itotal_raw;
    out->tmos_raw   = g_tmos_raw;
    out->flags      = g_flags;
}

} // extern "C"
