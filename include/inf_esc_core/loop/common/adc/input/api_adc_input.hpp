#pragma once
/**
 * @file api_adc_input.hpp
 * @brief Common ADC raw input provider (Core).
 *
 * Provides raw DC-side measurements needed by Safety and the inner-loop
 * pipelines. Common infra contract shared by motor and adc pipelines.
 *
 * Raw channels (minimal Core set):
 *  - vbus_raw   : DC link voltage (raw units)
 *  - itotal_raw : DC current or total current proxy (raw units)
 *  - tmos_raw   : MOSFET temperature (raw units)
 *
 * Concurrency: single producer (the inner loop) calls make_snapshot once
 * per tick. Backend ABI in detail::; selected by CMake.
 *
 * This header is POD-like and avoids the standard library.
 *
 * [placeholder-version: api_adc_input.hpp v3]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::loop::common::adc::input::api {

    using base::u16;

    /**
     * @brief Raw ADC input snapshot (8 bytes, 2-byte aligned).
     *
     * Notes:
     * - "raw" is platform-normalized integer representation.
     * - Scaling to physical units belongs to external providers or outer diagnostics, not Core.
     *
     * Wire layout is fixed and validated by the static_asserts below. Adding,
     * removing, or reordering fields is an ABI break and requires bumping the
     * revision symbol (inf_esc_core_adc_input_api_rev_N) so that downstream
     * boards fail to link against an outdated header.
     *
     * Flags field semantics (bit positions, all clear by default):
     * - Bit 0  (kAdcFlagVbusUnavailable):    board has no ADC vbus channel;
     *                                         consumers SHOULD skip vbus
     *                                         range / under-voltage checks.
     * - Bit 1  (kAdcFlagCurrentUnavailable): board has no ADC current channel;
     *                                         consumers SHOULD skip current
     *                                         limiting / over-current checks.
     * - Bit 2  (kAdcFlagTempUnavailable):    board has no MOSFET temp sensor;
     *                                         consumers SHOULD skip thermal
     *                                         derate / thermal-fault checks.
     * - Bit 3..15 are reserved for future canonical bits and MUST be left zero
     *   by backends until a higher revision symbol assigns them.
     *
     * Backends MUST NOT set unspecified bits; doing so is undefined behaviour
     * from the consumer's point of view. The unavailable-* bits are additive
     * — a backend may set zero, one, two, or three of them depending on which
     * physical channels the board carries.
     */
    struct AdcInputSnapshot {
        u16 vbus_raw = 0;
        u16 itotal_raw = 0;
        u16 tmos_raw = 0;
        u16 flags = 0;
    };

    inline constexpr u16 kAdcFlagVbusUnavailable    = 0x0001u;
    inline constexpr u16 kAdcFlagCurrentUnavailable = 0x0002u;
    inline constexpr u16 kAdcFlagTempUnavailable    = 0x0004u;

    static_assert(sizeof(AdcInputSnapshot) == 8,
        "AdcInputSnapshot ABI size must be exactly 8 bytes; bump rev symbol on intentional change");
    static_assert(alignof(AdcInputSnapshot) == 2,
        "AdcInputSnapshot must be 2-byte aligned to match wire layout");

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
        // Linker-pinned revision gate: invoking the noexcept no-op symbol
        // guarantees the rev_1 symbol is required at link time even with
        // aggressive LTO/DCE; a missing or mismatched HAL/board side fails
        // to link instead of UB at runtime.
        detail::inf_esc_core_adc_input_api_rev_1();

        detail::inf_esc_core_adc_input_init();
    }

    inline void make_snapshot(AdcInputSnapshot& out) noexcept {
        detail::inf_esc_core_adc_input_make_snapshot(&out);
    }

} // namespace inf_esc_core::loop::common::adc::input::api
