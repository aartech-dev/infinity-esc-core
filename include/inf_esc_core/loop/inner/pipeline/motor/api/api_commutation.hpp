#pragma once
/**
 * @file api_commutation.hpp
 * @brief Commutation-level concepts for the motor pipeline (Core).
 *
 * Core provides 6-step commutation via PhaseState. Higher-order commutation
 * schemes are external-provider extensions selected through the CMake hook
 * inf_esc_extend_motor_scheme_selection; the runtime ABI for those is
 * declared in api_motor.hpp (inf_esc_core_motor_scheme_step et al.).
 *
 * [placeholder-version: api_commutation.hpp v2]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_actuation.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::api::commutation {

    using api::PhaseState;
    using api::PhaseDrive;

    /**
     * @brief Reserved for a future commutation command API.
     *
     * No consumer reads this struct in Core today. It is preserved so the
     * namespace has a stable shape if a future revision introduces an
     * input-side command record (e.g. an explicit sector or pre-resolved
     * phase pattern). External providers must not assume this struct is
     * part of any current ABI; the live runtime entry is
     * inf_esc_core_motor_scheme_step in api_motor.hpp.
     */
    struct CommutationCommand {
        base::u8  sector = 0;       // 6-step convention: [0..5]
        base::u8  _reserved0 = 0;
        base::u16 _reserved1 = 0;
        PhaseState phase{};         // Optional explicit phase state.
        base::u32 flags = 0;
    };

} // namespace inf_esc_core::loop::inner::pipeline::motor::api::commutation
