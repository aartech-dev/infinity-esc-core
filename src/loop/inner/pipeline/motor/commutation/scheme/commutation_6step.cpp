/*
 * @file commutation_6step.cpp
 * @brief Core 6-step commutation scheme producing PhaseState only.
 *
 * This TU is selected compile-time. It must remain minimal and deterministic.
 *
 * Contract:
 * - Commutation decides phase state from SensorsSnapshot (sector_0_5).
 * - It does NOT compute duties and does NOT implement braking.
 * - Modulation layer maps ControlSnapshot + intents into duties and ActuationMode.
 *
 * [placeholder-version: commutation_6step.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::commutation {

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
  switch (sector_0_5) {
    case 0: return make_phase(motor_api::PhaseDrive::high, motor_api::PhaseDrive::low,  motor_api::PhaseDrive::floating);
    case 1: return make_phase(motor_api::PhaseDrive::high, motor_api::PhaseDrive::floating, motor_api::PhaseDrive::low);
    case 2: return make_phase(motor_api::PhaseDrive::floating, motor_api::PhaseDrive::high, motor_api::PhaseDrive::low);
    case 3: return make_phase(motor_api::PhaseDrive::low,  motor_api::PhaseDrive::high, motor_api::PhaseDrive::floating);
    case 4: return make_phase(motor_api::PhaseDrive::low,  motor_api::PhaseDrive::floating, motor_api::PhaseDrive::high);
    default: return make_phase(motor_api::PhaseDrive::floating, motor_api::PhaseDrive::low,  motor_api::PhaseDrive::high);
  }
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

} // namespace inf_esc_core::loop::inner::pipeline::motor::commutation

extern "C" {

void inf_esc_core_motor_scheme_init() noexcept {
  // No persistent state in Core 6-step commutation.
}

void inf_esc_core_motor_scheme_step(
    const inf_esc_core::loop::inner::pipeline::motor::api::InputSnapshot* /*in*/,
    const inf_esc_core::loop::inner::pipeline::motor::api::SensorsSnapshot* s,
    const inf_esc_core::loop::inner::pipeline::motor::api::ControlSnapshot* /*c*/,
    inf_esc_core::loop::inner::pipeline::motor::api::ActuationFrame* out_frame) noexcept {

  using motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

  if (!out_frame) {
    return;
  }

  motor_api::ActuationFrame f{};
  inf_esc_core::loop::inner::pipeline::motor::commutation::fill_safe_default(f);

  if (!s) {
    *out_frame = f;
    return;
  }

  const motor_api::PhaseState ps =
      inf_esc_core::loop::inner::pipeline::motor::commutation::phase_for_sector(s->sector_0_5);

  f.phase = ps;

  // Duties are intentionally left as zero here.
  // Modulation layer is responsible for mapping drive/brake to duty and mode.
  *out_frame = f;
}

} // extern "C"
