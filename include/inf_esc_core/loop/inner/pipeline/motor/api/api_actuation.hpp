#pragma once
/**
 * @file api_actuation.hpp
 * @brief Unified actuation frame contract for the motor pipeline (Core).
 *
 * Actuation frame format v6 (header file v4). Consumed by the inner fast
 * loop apply_actuation(frame). Intentionally POD-like; no standard library
 * types.
 *
 * Frame format v6:
 *  - Explicit modes: floating (coast), drive (commutation), brake (active).
 *  - Core fields:
 *      - drive mode: high-side PWM duty magnitude (commutation defines PhaseState)
 *      - brake mode: low-side short PWM strength (PhaseState ignored)
 *  - Optional extension payload (validity flagged):
 *      - blend_q15: blend strength [0..32767] when kActuationFlagBlendQ15Valid set
 *      - duty_abc:  per-phase duties [0..32767] when kActuationFlagDutyAbcValid set
 *
 * Hot path: an ActuationFrame is built and applied on every inner-loop
 * tick. Wire layout below is locked by the static_asserts at the bottom
 * of the file; any field reorder is an ABI break.
 *
 * [placeholder-version: api_actuation.hpp v4]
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
        u8 _reserved0 = 0;  // Pad to 4 bytes for predictable layout.
    };

    static_assert(sizeof(PhaseState) == 4, "PhaseState ABI size must be 4 bytes");
    static_assert(alignof(PhaseState) == 1, "PhaseState must be 1-byte aligned");

    struct DutyAbcQ15 {
        u16 a_q15 = 0;
        u16 b_q15 = 0;
        u16 c_q15 = 0;
        u16 _reserved0 = 0;  // Pad to 8 bytes (4*u16) for predictable layout.
    };

    static_assert(sizeof(DutyAbcQ15) == 8, "DutyAbcQ15 ABI size must be 8 bytes");
    static_assert(alignof(DutyAbcQ15) == 2, "DutyAbcQ15 must be 2-byte aligned");

    // ActuationFrame::flags bits.
    static constexpr u32 kActuationFlagBlendQ15Valid = (1u << 0);
    static constexpr u32 kActuationFlagDutyAbcValid  = (1u << 1);

    struct ActuationFrame {
        ActuationMode mode = ActuationMode::floating;

        // Used only in drive mode. Board may ignore in brake/floating modes.
        PhaseState phase{};

        // Q15 duty/strength in range [0..32767].
        //  - drive: duty magnitude for the active high-side phase(s)
        //  - brake: brake strength (low-side short PWM)
        u16 duty_q15 = 0;

        u16 _reserved = 0;  // Pad so flags lands on a 4-byte boundary.
        u32 flags = 0;

        // Frame format v6 extension payload (optional).
        // Validity is indicated by flags:
        //  - kActuationFlagBlendQ15Valid
        //  - kActuationFlagDutyAbcValid
        u16 blend_q15 = 0;
        u16 _reserved1 = 0;  // Pad so duty_abc lands on a 2-byte boundary.
        DutyAbcQ15 duty_abc{};
    };

    static_assert(sizeof(ActuationFrame) == 28,
        "ActuationFrame ABI size must be 28 bytes; bump rev symbol on intentional change");
    static_assert(alignof(ActuationFrame) == 4,
        "ActuationFrame must be 4-byte aligned to match wire layout");

} // namespace inf_esc_core::loop::inner::pipeline::motor::api
