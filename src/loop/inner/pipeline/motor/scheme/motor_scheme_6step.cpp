/*
 * @file motor_scheme_6step.cpp
 * @brief Core 6-step commutation scheme producing PhaseState-based ActuationFrame.
 *
 * This TU is selected compile-time. It must remain minimal and deterministic.
 *
 * Forward-only: drive magnitude is unsigned Q15 [0..32767].
 *
 * [placeholder-version: motor_scheme_6step.cpp v3]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::scheme {

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

static inline motor_api::PhaseState make_phase(
    motor_api::PhaseDrive a,
    motor_api::PhaseDrive b,
    motor_api::PhaseDrive c) noexcept {
  motor_api::PhaseState ps{};
  ps.a = a;
  ps.b = b;
  ps.c = c;
  ps._reserved0 = 0;
  return ps;
}

/*
 * 6-step table (two phases active, one floating).
 *
 * One common convention:
 * sector 0: A+ B-
 * sector 1: A+ C-
 * sector 2: B+ C-
 * sector 3: B+ A-
 * sector 4: C+ A-
 * sector 5: C+ B-
 */
static inline motor_api::PhaseState phase_for_sector(motor_api::u8 sector_0_5) noexcept {
  // Producer guarantees [0..5]. Default is still safe if violated.
  switch (sector_0_5) {
    case 0: return make_phase(motor_api::PhaseDrive::high, motor_api::PhaseDrive::low,  motor_api::PhaseDrive::floating);
    case 1: return make_phase(motor_api::PhaseDrive::high, motor_api::PhaseDrive::floating, motor_api::PhaseDrive::low);
    case 2: return make_phase(motor_api::PhaseDrive::floating, motor_api::PhaseDrive::high, motor_api::PhaseDrive::low);
    case 3: return make_phase(motor_api::PhaseDrive::low,  motor_api::PhaseDrive::high, motor_api::PhaseDrive::floating);
    case 4: return make_phase(motor_api::PhaseDrive::low,  motor_api::PhaseDrive::floating, motor_api::PhaseDrive::high);
    default: return make_phase(motor_api::PhaseDrive::floating, motor_api::PhaseDrive::low,  motor_api::PhaseDrive::high);
  }
}

static inline void fill_phase_state_duties(
    const motor_api::PhaseState& ps,
    motor_api::u16 magnitude_q15,
    motor_api::ActuationFrame& out) noexcept {

  out.duty_a_q15 = (ps.a == motor_api::PhaseDrive::high) ? magnitude_q15 : 0U;
  out.duty_b_q15 = (ps.b == motor_api::PhaseDrive::high) ? magnitude_q15 : 0U;
  out.duty_c_q15 = (ps.c == motor_api::PhaseDrive::high) ? magnitude_q15 : 0U;
  out._reserved2 = 0;
}

static inline void fill_safe_default(motor_api::ActuationFrame& out) noexcept {
  out.mode = motor_api::ActuationMode::phase_state;
  out._reserved0 = 0;
  out._reserved1 = 0;

  out.phase.a = motor_api::PhaseDrive::floating;
  out.phase.b = motor_api::PhaseDrive::floating;
  out.phase.c = motor_api::PhaseDrive::floating;
  out.phase._reserved0 = 0;

  out.duty_a_q15 = 0;
  out.duty_b_q15 = 0;
  out.duty_c_q15 = 0;
  out._reserved2 = 0;

  out.flags = 0;
}

} // namespace inf_esc_core::loop::inner::pipeline::motor::scheme

extern "C" {

void inf_esc_core_motor_scheme_init() noexcept {
  // No persistent state in Core 6-step for now.
}

void inf_esc_core_motor_scheme_step(
    const inf_esc_core::loop::inner::pipeline::motor::api::InputSnapshot* in,
    const inf_esc_core::loop::inner::pipeline::motor::api::SensorsSnapshot* s,
    const inf_esc_core::loop::inner::pipeline::motor::api::ControlSnapshot* c,
    inf_esc_core::loop::inner::pipeline::motor::api::ActuationFrame* out_frame) noexcept {

  using motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

  if (!out_frame) {
    return;
  }

  motor_api::ActuationFrame f{};

  // Safe default if snapshots are missing or drive is zero: float all phases and zero duty.
  if (!in || !s || !c || (c->drive_q15 == 0)) {
    inf_esc_core::loop::inner::pipeline::motor::scheme::fill_safe_default(f);
    *out_frame = f;
    return;
  }

  const motor_api::PhaseState ps = inf_esc_core::loop::inner::pipeline::motor::scheme::phase_for_sector(s->sector_0_5);

  f.mode = motor_api::ActuationMode::phase_state;
  f._reserved0 = 0;
  f._reserved1 = 0;
  f.phase = ps;

  inf_esc_core::loop::inner::pipeline::motor::scheme::fill_phase_state_duties(ps, c->drive_q15, f);

  f.flags = 0;
  *out_frame = f;
}

} // extern "C"
