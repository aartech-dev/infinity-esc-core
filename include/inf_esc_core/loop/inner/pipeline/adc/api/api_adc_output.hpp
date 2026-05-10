#pragma once
/*
 * @file api_adc_output.hpp
 * @brief ADC output pipeline API (Core stub contract).
 *
 * This API represents an optional DC output pipeline (e.g. DC-DC, PWM stages).
 * Core default is a stub that produces "disabled" output.
 * An external provider may provide a real implementation via an extension hook.
 *
 * [placeholder-version: api_adc_output.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/common/adc/input/api_adc_input.hpp>

namespace inf_esc_core::loop::inner::pipeline::adc::api {

    using base::u16;
    using base::u32;

    enum class OutputMode : u16 {
        disabled = 0,
        enabled  = 1
      };

    /**
     * @brief Control snapshot for the ADC output pipeline (target request).
     * External providers may extend internally, but this Core contract remains minimal.
     */
    struct AdcControlSnapshot {
        u16 target_q15 = 0; // [0..32767]
        u16 flags = 0;
    };

    /**
     * @brief Actuation frame produced by the ADC output pipeline.
     * In Core stub, this remains disabled with zero duty.
     */
    struct AdcActuationFrame {
        OutputMode mode = OutputMode::disabled;
        u16 duty_q15 = 0;   // [0..32767]
        u32 flags = 0;
    };

    extern "C" {

    void inf_esc_core_adc_pipeline_init() noexcept;

    void inf_esc_core_adc_pipeline_tick(
        const inf_esc_core::loop::common::adc::input::api::AdcInputSnapshot* in,
        const AdcControlSnapshot* c,
        AdcActuationFrame* out) noexcept;

    } // extern "C"

} // namespace inf_esc_core::loop::inner::pipeline::adc::api
