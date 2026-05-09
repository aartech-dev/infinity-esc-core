#pragma once
/*
 * @file api_adc_input.hpp
 * @brief Common ADC raw input provider (Core).
 *
 * Provides raw DC-side measurements needed by Safety and pipelines.
 * This is a common infra contract shared by motor and adc pipelines.
 *
 * Raw channels (minimal Core set):
 * - vbus_raw   : DC link voltage (raw units)
 * - itotal_raw : DC current or total current proxy (raw units)
 * - tmos_raw   : MOSFET temperature (raw units)
 *
 * This header is intentionally POD-like and avoids standard library types.
 *
 * [placeholder-version: api_adc_input.hpp v2]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::loop::common::adc::input::api {

    using base::u16;

    /**
     * @brief Raw ADC input snapshot (8 bytes).
     *
     * Notes:
     * - "raw" is platform-normalized integer representation.
     * - Scaling to physical units belongs to external providers or outer diagnostics, not Core.
     */
    struct AdcInputSnapshot {
        u16 vbus_raw = 0;
        u16 itotal_raw = 0;
        u16 tmos_raw = 0;
        u16 flags = 0;
    };

    namespace detail {

        extern "C" {

        // Link-time API revision gate for this header contract.
        void inf_esc_core_adc_input_api_rev_1() noexcept;

        // Backend lifecycle.
        void inf_esc_core_adc_input_init() noexcept;

        // Fill snapshot using selected backend (typically via platform ABI).
        void inf_esc_core_adc_input_make_snapshot(AdcInputSnapshot* out) noexcept;

        } // extern "C"

    } // namespace detail

    inline void init() noexcept {
        // Strong reference to the revision symbol without runtime branches.
        void (*volatile rev)() noexcept = &detail::inf_esc_core_adc_input_api_rev_1;
        (void)rev;

        detail::inf_esc_core_adc_input_init();
    }

    inline void make_snapshot(AdcInputSnapshot& out) noexcept {
        detail::inf_esc_core_adc_input_make_snapshot(&out);
    }

} // namespace inf_esc_core::loop::common::adc::input::api
