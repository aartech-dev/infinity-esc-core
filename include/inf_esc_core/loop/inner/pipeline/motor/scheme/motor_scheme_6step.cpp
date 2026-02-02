/*
 * @file motor_scheme_6step.cpp
 * @brief Core 6-step motor commutation scheme TU.
 *
 * This TU provides the unified motor scheme C symbols consumed by api_motor.hpp.
 * It maps a commutation sector [0..5] into a PhaseState and produces an ActuationFrame.
 *
 * Engine may replace this TU via the extension hook (12-step, FOC, etc.).
 *
 * [placeholder-version: motor_scheme_6step.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::scheme::detail {

static inline base::u16 clamp_q15(base::u16 v) noexcept {
    const base::u16 kMax = static_cast<base::u16>(32767U);
    return (v > kMax) ? kMax : v;
}

static inline base::u8 sector_mod6(base::u8 s) noexcept {
    return static_cast<base::u8>(s % 6U);
}

static constexpr api::PhaseState kPhaseBySector[6] = {
        // Sector 0: A high, B low,  C float
        { api::PhaseDrive::high,  api::PhaseDrive::low,   api::PhaseDrive::floating, 0 },
        // Sector 1: A high, C low,  B float
        { api::PhaseDrive::high,  api::PhaseDrive::floating, api::PhaseDrive::low,   0 },
        // Sector 2: B high, C low,  A float
        { api::PhaseDrive::floating, api::PhaseDrive::high,  api::PhaseDrive::low,   0 },
        // Sector 3: B high, A low,  C float
        { api::PhaseDrive::low,   api::PhaseDrive::high,  api::PhaseDrive::floating, 0 },
        // Sector 4: C high, A low,  B float
        { api::PhaseDrive::low,   api::PhaseDrive::floating, api::PhaseDrive::high,  0 },
        // Sector 5: C high, B low,  A float
        { api::PhaseDrive::floating, api::PhaseDrive::low,   api::PhaseDrive::high,  0 },
};

static inline base::u16 pick_drive_q15(
        const api::motor::InputSnapshot* in,
        const api::motor::ControlSnapshot* c) noexcept {
    if (c != nullptr) {
        return clamp_q15(c->drive_q15);
    }
    if (in != nullptr) {
        return clamp_q15(in->throttle_q15);
    }
    return 0;
}

} // namespace inf_esc_core::loop::inner::pipeline::motor::scheme::detail

extern "C" {

void inf_esc_core_motor_scheme_init() noexcept {
    // Core 6-step has no dynamic init requirements.
}

void inf_esc_core_motor_scheme_step(
        const inf_esc_core::loop::inner::pipeline::motor::api::motor::InputSnapshot* in,
        const inf_esc_core::loop::inner::pipeline::motor::api::motor::SensorsFastSnapshot* s,
        const inf_esc_core::loop::inner::pipeline::motor::api::motor::ControlSnapshot* c,
        inf_esc_core::loop::inner::pipeline::motor::api::ActuationFrame* out) noexcept {

    if (out == nullptr) {
        return;
    }

    const base::u16 drive = inf_esc_core::loop::inner::pipeline::motor::scheme::detail::pick_drive_q15(in, c);

    base::u8 sector = 0;
    if (s != nullptr) {
        sector = inf_esc_core::loop::inner::pipeline::motor::scheme::detail::sector_mod6(s->comm_sector);
    }

    const auto phase = inf_esc_core::loop::inner::pipeline::motor::scheme::detail::kPhaseBySector[sector];

    api::ActuationFrame f{};
    f.mode = api::ActuationMode::phase_state;
    f.phase = phase;

    // For 6-step we PWM the active "high" phase.
    // duty for other phases is left at 0 and can be ignored by apply_actuation().
    f.duty_a_q15 = (phase.a == api::PhaseDrive::high) ? drive : 0;
    f.duty_b_q15 = (phase.b == api::PhaseDrive::high) ? drive : 0;
    f.duty_c_q15 = (phase.c == api::PhaseDrive::high) ? drive : 0;

    // Propagate minimal flags for debugging/telemetry.
    // More detailed safety flags should be handled by the inner loop pre/post checks.
    base::u32 flags = 0;
    if (in != nullptr) {
        flags |= in->flags;
    }
    if (s != nullptr) {
        flags |= s->flags;
    }
    if (c != nullptr) {
        flags |= c->flags;
    }
    f.flags = flags;

    *out = f;
}

} // extern "C"
