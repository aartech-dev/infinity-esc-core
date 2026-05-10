#pragma once
/**
 * @file api_adc_output.hpp
 * @brief ADC output pipeline API (Core stable extension contract).
 *
 * Optional output-side counterpart to the common ADC input pipeline. On a
 * motor-side build this pipeline is intentionally a no-op (the Core stub
 * returns mode=disabled, duty=0). It exists as a stable extension surface
 * so the same Core wiring can run on an upstream/downstream device that
 * actually drives an ADC output peripheral; the device-side build then
 * supplies a real TU through the extension hook in the matching
 * CMakeLists.txt.
 *
 * Hot path: tick() runs once per inner-loop tick whenever the pipeline
 * is linked, regardless of which backend implements it. Treat changes to
 * the wire layouts below as ABI breaks and bump the rev symbol.
 *
 * Concurrency: single producer (the inner loop). Snapshots are filled
 * once per tick by the caller; tick() reads them and writes one output
 * frame in place.
 *
 * Wire layout is locked by the static_asserts at the bottom of the file.
 *
 * [placeholder-version: api_adc_output.hpp v2]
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
     *
     * External providers may extend internally, but this Core contract
     * remains minimal so the on-the-wire layout stays predictable across
     * device-side and motor-side builds.
     */
    struct AdcControlSnapshot {
        u16 target_q15 = 0; // [0..32767]
        // Reserved bitmask for future control-side signalling. Bits 0..15
        // MUST be left zero by producers until a higher revision symbol
        // assigns them.
        u16 flags = 0;
    };

    static_assert(sizeof(AdcControlSnapshot) == 4,
        "AdcControlSnapshot ABI size must be 4 bytes; bump rev symbol on intentional change");
    static_assert(alignof(AdcControlSnapshot) == 2,
        "AdcControlSnapshot must be 2-byte aligned to match wire layout");

    /**
     * @brief Actuation frame produced by the ADC output pipeline.
     *
     * In the Core stub this remains disabled with zero duty. An external
     * TU may produce a fully populated frame for the device-side build.
     */
    struct AdcActuationFrame {
        OutputMode mode = OutputMode::disabled;
        u16 duty_q15 = 0;   // [0..32767]
        // Reserved bitmask for future actuation-side signalling. Bits
        // 0..31 MUST be left zero by producers until a higher revision
        // symbol assigns them.
        u32 flags = 0;
    };

    static_assert(sizeof(AdcActuationFrame) == 8,
        "AdcActuationFrame ABI size must be 8 bytes; bump rev symbol on intentional change");
    static_assert(alignof(AdcActuationFrame) == 4,
        "AdcActuationFrame must be 4-byte aligned to match wire layout");

    namespace detail {

        extern "C" {

        // Link-time API revision gate for this header contract.
        // The selected backend TU must define this exact symbol.
        void inf_esc_core_adc_pipeline_api_rev_1() noexcept;

        // Backend lifecycle.
        void inf_esc_core_adc_pipeline_init() noexcept;

        // One tick of the ADC output pipeline. The caller owns all three
        // snapshot pointers; the backend writes one AdcActuationFrame in
        // place into *out.
        void inf_esc_core_adc_pipeline_tick(
            const inf_esc_core::loop::common::adc::input::api::AdcInputSnapshot* in,
            const AdcControlSnapshot* c,
            AdcActuationFrame* out) noexcept;

        } // extern "C"

    } // namespace detail

    inline void init() noexcept {
        // Linker-pinned revision gate: invoking the noexcept rev_1 symbol
        // forces the backend TU to provide it at link time even with
        // aggressive LTO/DCE. A missing or mismatched backend fails to
        // link instead of producing UB at runtime.
        detail::inf_esc_core_adc_pipeline_api_rev_1();

        detail::inf_esc_core_adc_pipeline_init();
    }

    inline void tick(
        const inf_esc_core::loop::common::adc::input::api::AdcInputSnapshot* in,
        const AdcControlSnapshot* c,
        AdcActuationFrame* out) noexcept {
        detail::inf_esc_core_adc_pipeline_tick(in, c, out);
    }

} // namespace inf_esc_core::loop::inner::pipeline::adc::api
