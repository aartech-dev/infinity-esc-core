/**
 * @file core_stub.cpp
 * @brief Bare baseline TU for the ADC output pipeline (Core).
 *
 * Selected by CMake when no external ADC output backend is registered
 * (the typical motor-side build). Provides the unified ADC pipeline C
 * symbols defined in api_adc_output.hpp by emitting a default-init
 * AdcActuationFrame: mode=disabled, duty=0, flags=0.
 *
 * Hot-path role: this is NOT a no-op test fixture. When linked it runs
 * on the inner-loop tick path the same as any device-side backend; the
 * single value-init store is intentional, branchless and trivially
 * inlined by the compiler. Treat changes here with the same scrutiny as
 * an external backend TU.
 *
 * Concurrency: stateless. Safe to call from the inner-loop producer.
 *
 * [placeholder-version: core_stub.cpp v3]
 */

#include <inf_esc_core/loop/inner/pipeline/adc/api/api_adc_output.hpp>

namespace adc_api = inf_esc_core::loop::inner::pipeline::adc::api;

extern "C" {

void inf_esc_core_adc_pipeline_api_rev_1() noexcept {}

void inf_esc_core_adc_pipeline_init() noexcept {}

void inf_esc_core_adc_pipeline_tick(
    const inf_esc_core::loop::common::adc::input::api::AdcInputSnapshot* /*in*/,
    const adc_api::AdcControlSnapshot* /*c*/,
    adc_api::AdcActuationFrame* out) noexcept {
    if (!out) {
        return;
    }
    // Value-init zeroes every field including mode=disabled and any
    // future additions. The explicit per-field assignments earlier
    // versions used have been dropped to avoid drift if the struct grows.
    *out = adc_api::AdcActuationFrame{};
}

} // extern "C"
