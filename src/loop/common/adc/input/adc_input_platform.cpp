/**
 * @file adc_input_platform.cpp
 * @brief Platform ADC raw input backend TU (Core).
 *
 * Provides the unified ADC input C symbols defined in api_adc_input.hpp
 * by delegating to the platform ADC HAL declared in
 * detail/api_platform_adc.hpp. Stateless apart from the platform layer's
 * own capture / DMA / decimation state.
 *
 * Concurrency: single producer (the inner loop). The unified accessors
 * are read once per tick by the snapshot builder.
 *
 * Hot path: make_snapshot is a single direct call into the HAL; the
 * compiler typically inlines the HAL stub on LTO builds.
 *
 * [placeholder-version: adc_input_platform.cpp v5]
 */

#include <inf_esc_core/loop/common/adc/input/api_adc_input.hpp>
#include <inf_esc_core/loop/common/adc/input/detail/api_platform_adc.hpp>

namespace adc_input_api = inf_esc_core::loop::common::adc::input::api;

extern "C" {

void inf_esc_core_adc_input_api_rev_1() noexcept {}

void inf_esc_core_adc_input_init() noexcept {
    // Linker-pinned revision gate for the HAL/board side: invoking the
    // noexcept rev_1 symbol forces it to be required at link time even
    // with aggressive LTO/DCE. A missing or mismatched HAL fails to link
    // instead of producing UB at runtime.
    inf_esc_core_hal_adc_api_rev_1();

    inf_esc_core_hal_adc_init();
}

void inf_esc_core_adc_input_make_snapshot(
    adc_input_api::AdcInputSnapshot* out) noexcept {
    if (!out) {
        return;
    }
    inf_esc_core_hal_adc_make_snapshot(out);
}

} // extern "C"
