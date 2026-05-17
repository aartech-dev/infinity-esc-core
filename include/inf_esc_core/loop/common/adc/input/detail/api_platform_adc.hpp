#pragma once
/**
 * @file api_platform_adc.hpp
 * @brief Platform ADC ABI for Core adc/input backends (detail).
 *
 * Internal to the platform-side ADC backend TU. Declares the platform-
 * provided ADC capture / sampler ABI. The Core common ADC input pipeline
 * consumes the unified ADC input symbols via api_adc_input.hpp; exactly
 * one backend TU must be linked to provide those symbols.
 *
 * This header is not a public contract for pipelines — it is for backend
 * TUs only. Implementations live in the board/MCU repo (platform layer).
 *
 * Concurrency: single producer (the inner loop). The platform layer owns
 * any DMA / capture / decimation state.
 *
 * [placeholder-version: api_platform_adc.hpp v4]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/common/adc/input/api_adc_input.hpp>

extern "C" {

/**
 * @brief Link-time revision gate for platform ADC ABI rev 1.
 *
 * The board/MCU repo must define this symbol.
 */
void inf_esc_core_hal_adc_api_rev_1() noexcept;

/**
 * @brief Initialize platform ADC sampling/capture.
 */
void inf_esc_core_hal_adc_init() noexcept;

/**
 * @brief Read latest raw snapshot (non-blocking).
 */
void inf_esc_core_hal_adc_make_snapshot(
    inf_esc_core::loop::common::adc::input::api::AdcInputSnapshot* out) noexcept;

} // extern "C"
