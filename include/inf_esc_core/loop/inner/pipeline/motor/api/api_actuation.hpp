#pragma once
/*
 * @file api_actuation.hpp
 * @brief Unified actuation frame contract for motor pipeline (Core).
 *
 * This contract is consumed by the inner fast loop apply_actuation(frame).
 * It is intentionally POD-like and avoids standard library types.
 *
 * Actuation v6:
 * - Explicit modes: floating (coast), drive (normal commutation), brake (active braking).
 * - Backward-compatible v5 fields remain:
 *   - drive: high-side PWM duty magnitude (commutation defines PhaseState)
 *   - brake: low-side short PWM strength (PhaseState ignored)
 * - Optional blend extension fields:
 *   - blend_q15: blend strength [0..32767] when kActuationFlagBlendQ15Valid is set
 *   - duty_abc: per-phase duties [0..32767] when kActuationFlagDutyAbcValid is set
 *
 * [placeholder-version: api_actuation.hpp v3]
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

    struct DutyAbcQ15 {
        u16 a_q15 = 0;
        u16 b_q15 = 0;
        u16 c_q15 = 0;
        u16 _reserved0 = 0;
    };

    // ActuationFrame::flags bits.
    static constexpr u32 kActuationFlagBlendQ15Valid = (1u << 0);
    static constexpr u32 kActuationFlagDutyAbcValid  = (1u << 1);

    struct ActuationFrame {
        ActuationMode mode = ActuationMode::floating;

        // Used only in drive mode. Board may ignore in brake/floating modes.
        PhaseState phase{};

        // Q15 duty/strength in range [0..32767].
        // - drive: duty magnitude for the active high-side phase(s)
        // - brake: brake strength (low-side short PWM)
        u16 duty_q15 = 0;

        // Kept for backward compatibility with v5 code paths.
        u16 _reserved = 0;
        u32 flags = 0;

        // Actuation v6 extension payload (optional).
        // Validity is indicated by flags:
        // - kActuationFlagBlendQ15Valid
        // - kActuationFlagDutyAbcValid
        u16 blend_q15 = 0;
        u16 _reserved1 = 0;
        DutyAbcQ15 duty_abc{};
    };

} // namespace inf_esc_core::loop::inner::pipeline::motor::api
