#pragma once
/*
 * @file api_platform_adc.hpp
 * @brief Platform ADC ABI for Core adc/input backends (detail).
 *
 * Implementations are provided by the board/MCU repo (platform layer).
 * This header is not a public contract for pipelines. It is for backend TUs only.
 *
 * [placeholder-version: api_platform_adc.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/common/adc/input/api_adc_input.hpp>

extern "C" {

/**
 * @brief Link-time revision gate for platform ADC ABI rev 1.
 *
 * The board/MCU repo must define this symbol.
 */
void inf_esc_platform_adc_api_rev_1() noexcept;

/**
 * @brief Initialize platform ADC sampling/capture.
 */
void inf_esc_platform_adc_init() noexcept;

/**
 * @brief Read latest raw snapshot (non-blocking).
 */
void inf_esc_platform_adc_make_snapshot(
    inf_esc_core::loop::common::adc::input::api::AdcInputSnapshot* out) noexcept;

} // extern "C"
