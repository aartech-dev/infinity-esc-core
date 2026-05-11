#pragma once
/**
 * @file api_modulation.hpp
 * @brief Modulation concepts and ABI for the motor pipeline (Core).
 *
 * Modulation converts commutation intent into an ActuationFrame. The actual
 * application to hardware is done by the inner-loop apply_actuation(frame).
 *
 * Mode priority (deterministic, safety-first):
 *   1. brake  — when state.brake_strength_q15 > 0, brake mode wins regardless
 *               of the drive value.
 *   2. drive  — when state.control.drive_q15 > 0 and brake is zero.
 *   3. floating — otherwise.
 *
 * ActuationFrame extension preservation in drive mode is controlled at
 * compile time by INF_ESC_CORE_MODULATION_EXTERNAL_EXTENSION:
 *   - undefined (default, pure Core): drive mode clears extension flags and
 *     payloads so apply_actuation never sees stale per-phase values.
 *   - defined: drive mode preserves extension flags and payloads, allowing a
 *     downstream commutation provider to populate them earlier in the tick.
 * Brake and floating modes always clear extension state.
 *
 * cfg parameter is part of the ABI for future per-pipeline modulation tuning;
 * the current implementation does not read it.
 *
 * [placeholder-version: api_modulation.hpp v2]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_actuation.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_pipeline_snapshots.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::api::modulation {

    using inf_esc_core::loop::inner::pipeline::motor::api::ActuationFrame;
    using inf_esc_core::loop::inner::pipeline::motor::api::PipelineConfigSnapshot;
    using inf_esc_core::loop::inner::pipeline::motor::api::PipelineStateSnapshot;

    // Reserved for a future modulation-input API extension. Currently no
    // consumer reads this struct; it is kept so the namespace has a stable
    // shape if a future revision adds a producer-side input record.
    struct ModulationInput {
        base::u16 magnitude_q15 = 0; // [0..32767]
        base::u16 _reserved0    = 0;
        base::u32 flags         = 0;
    };

    extern "C" {

    void inf_esc_core_motor_modulation_api_rev_1() noexcept;

    void inf_esc_core_motor_modulation_step(
        const PipelineConfigSnapshot* cfg,
        const PipelineStateSnapshot* state,
        ActuationFrame* frame) noexcept;

    } // extern "C"

    inline void init() noexcept {
        // Linker-pinned revision gate: invoking the noexcept rev_1 symbol
        // forces it to be required at link time even with aggressive LTO/DCE.
        inf_esc_core_motor_modulation_api_rev_1();
    }

    inline void step(
        const PipelineConfigSnapshot& cfg,
        const PipelineStateSnapshot& state,
        ActuationFrame& frame) noexcept {
        inf_esc_core_motor_modulation_step(&cfg, &state, &frame);
    }

} // namespace inf_esc_core::loop::inner::pipeline::motor::api::modulation
