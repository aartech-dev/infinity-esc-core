#pragma once
/*
 * @file api_modulation.hpp
 * @brief Modulation concepts for the motor pipeline (Core).
 *
 * Modulation converts commutation intent into an ActuationFrame.
 * The actual application to hardware is done by inner loop apply_actuation(frame).
 *
 * [placeholder-version: api_modulation.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_actuation.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::api::modulation {

    using api::ActuationFrame;

    struct ModulationInput {
        base::u16 magnitude_q15 = 0; // [0..32767]
        base::u16 _reserved0    = 0;
        base::u32 flags         = 0;
    };

} // namespace inf_esc_core::loop::inner::pipeline::motor::api::modulation
