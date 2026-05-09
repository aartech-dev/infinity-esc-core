#pragma once
/*
 * @file api_commutation.hpp
 * @brief Commutation-level concepts for the motor pipeline (Core).
 *
 * Core provides 6-step commutation via PhaseState.
 * Higher-order schemes (12-step, FOC) are external-provider extensions.
 *
 * [placeholder-version: api_commutation.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_actuation.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::api::commutation {

    using api::PhaseState;
    using api::PhaseDrive;

    struct CommutationCommand {
        // For 6-step: sector in [0..5].
        base::u8  sector = 0;
        base::u8  _reserved0 = 0;
        base::u16 _reserved1 = 0;

        // Optional explicit phase state. If provided by a scheme, it can bypass sector mapping.
        PhaseState phase{};
        base::u32 flags = 0;
    };

} // namespace inf_esc_core::loop::inner::pipeline::motor::api::commutation
