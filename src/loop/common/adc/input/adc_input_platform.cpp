/*
* @file adc_input_platform.cpp
 * @brief Platform-based adc/input backend TU (Core).
 *
 * Implements Core unified adc/input C symbols by calling platform ADC ABI.
 *
 * [placeholder-version: adc_input_platform.cpp v1]
 */

#include <inf_esc_core/loop/common/adc/input/api_adc_input.hpp>
#include <inf_esc_core/loop/common/adc/input/detail/api_platform_adc.hpp>

extern "C" {

void inf_esc_core_adc_input_api_rev_1() noexcept {}

void inf_esc_core_adc_input_init() noexcept {
    // Strong reference to platform ABI revision gate.
    volatile void (*rev)() noexcept = &inf_esc_platform_adc_api_rev_1;
    (void)rev;

    inf_esc_platform_adc_init();
}

void inf_esc_core_adc_input_make_snapshot(
    inf_esc_core::loop::common::adc::input::api::AdcInputSnapshot* out) noexcept {

    if (!out) {
        return;
    }
    inf_esc_platform_adc_make_snapshot(out);
}

} // extern "C"
