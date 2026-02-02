/*
* @file adc_input_host_stub.cpp
 * @brief Host stub adc/input backend TU (Core).
 *
 * Used when no MCU platform ADC is available.
 *
 * [placeholder-version: adc_input_host_stub.cpp v1]
 */

#include <inf_esc_core/loop/common/adc/input/api_adc_input.hpp>

extern "C" {

void inf_esc_core_adc_input_api_rev_1() noexcept {}

void inf_esc_core_adc_input_init() noexcept {}

void inf_esc_core_adc_input_make_snapshot(
    inf_esc_core::loop::common::adc::input::api::AdcInputSnapshot* out) noexcept {

    if (!out) {
        return;
    }
    *out = inf_esc_core::loop::common::adc::input::api::AdcInputSnapshot{};
}

} // extern "C"
