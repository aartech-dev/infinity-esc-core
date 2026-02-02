#pragma once
/*
 * @file api_actuation.hpp
 * @brief Unified actuation frame contract for motor pipeline (Core).
 *
 * This contract is consumed by the inner fast loop apply_actuation(frame).
 * It is intentionally POD-like and avoids standard library types.
 *
 * [placeholder-version: api_actuation.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::api {

    enum class ActuationMode : base::u8 {
        phase_state = 0,
        duty_abc    = 1,
    };

    enum class PhaseDrive : base::u8 {
        floating = 0,
        high     = 1,
        low      = 2,
    };

    struct PhaseState {
        PhaseDrive a = PhaseDrive::floating;
        PhaseDrive b = PhaseDrive::floating;
        PhaseDrive c = PhaseDrive::floating;
        base::u8   _reserved0 = 0;
    };

    struct ActuationFrame {
        ActuationMode mode = ActuationMode::phase_state;
        base::u8      _reserved0 = 0;
        base::u16     _reserved1 = 0;

        PhaseState phase{};

        // Q15 duty values in range [0..32767].
        // Interpretation depends on mode:
        // - phase_state: duty applies to the active "high" phase (others may be ignored)
        // - duty_abc: all three duties are used
        base::u16 duty_a_q15 = 0;
        base::u16 duty_b_q15 = 0;
        base::u16 duty_c_q15 = 0;
        base::u16 _reserved2 = 0;

        base::u32 flags = 0;
    };

} // namespace inf_esc_core::loop::inner::pipeline::motor::api
