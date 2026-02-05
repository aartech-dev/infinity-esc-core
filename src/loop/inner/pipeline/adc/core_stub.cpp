/*
* @file core_stub.cpp
 * @brief Core stub implementation for ADC output pipeline.
 *
 * Default behavior: disabled output, zero duty.
 *
 * [placeholder-version: core_stub.cpp v2]
 */

#include <inf_esc_core/loop/inner/pipeline/adc/api/api_adc_output.hpp>

namespace adc_api = inf_esc_core::loop::inner::pipeline::adc::api;

extern "C" {

void inf_esc_core_adc_pipeline_init() noexcept {}

void inf_esc_core_adc_pipeline_tick(
    const inf_esc_core::loop::common::adc::input::api::AdcInputSnapshot* /*in*/,
    const inf_esc_core::loop::inner::pipeline::adc::api::AdcControlSnapshot* /*c*/,
    inf_esc_core::loop::inner::pipeline::adc::api::AdcActuationFrame* out) noexcept {

    if (!out) {
        return;
    }

    adc_api::AdcActuationFrame f{};
    f.mode = adc_api::OutputMode::disabled;
    f.duty_q15 = 0;
    f.flags = 0;
    *out = f;
}

} // extern "C"
