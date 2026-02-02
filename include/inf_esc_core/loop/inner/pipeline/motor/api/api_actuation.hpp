#pragma once
/*
 * @file api_actuation.hpp
 * @brief Unified actuation frame contract for motor pipeline (Core).
 *
 * This contract is consumed by the inner fast loop apply_actuation(frame).
 * It is intentionally POD-like and avoids standard library types.
 *
 * Actuation v5:
 * - Explicit modes: floating (coast), drive (normal commutation), brake (active braking).
 * - Single duty_q15 interpreted by mode:
 *   - drive: high-side PWM duty magnitude (commutation defines PhaseState)
 *   - brake: low-side short PWM strength (PhaseState ignored)
 *
 * [placeholder-version: api_actuation.hpp v2]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::api {

    using base::u8;
    using base::u16;
    using base::u32;

    enum class ActuationMode : u8 {
        floating = 0,  // Coast: all FETs open (high-Z)
        drive    = 1,  // Drive: commutation + high-side PWM (board-defined topology)
        brake    = 2,  // Brake: low-side short PWM (board-defined topology)
    };

    enum class PhaseDrive : u8 {
        floating = 0,
        high     = 1,
        low      = 2,
    };

    struct PhaseState {
        PhaseDrive a = PhaseDrive::floating;
        PhaseDrive b = PhaseDrive::floating;
        PhaseDrive c = PhaseDrive::floating;
        u8 _reserved0 = 0;
    };

    struct ActuationFrame {
        ActuationMode mode = ActuationMode::floating;

        // Used only in drive mode. Board may ignore in brake/floating modes.
        PhaseState phase{};

        // Q15 duty/strength in range [0..32767].
        // - drive: duty magnitude for the active high-side phase(s)
        // - brake: brake strength (low-side short PWM)
        u16 duty_q15 = 0;

        u16 _reserved = 0;
        u32 flags = 0;
    };

} // namespace inf_esc_core::loop::inner::pipeline::motor::api
