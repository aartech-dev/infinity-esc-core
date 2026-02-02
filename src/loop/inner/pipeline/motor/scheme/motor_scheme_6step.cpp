/*
 * @file motor_scheme_6step.cpp
 * @brief Core 6-step commutation scheme producing PhaseState-based ActuationFrame.
 *
 * This TU is selected compile-time. It must remain minimal and deterministic.
 *
 * [placeholder-version: motor_scheme_6step.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::scheme {

using api = inf_esc_core::loop::inner::pipeline::motor::api;
using base::u8;
using base::u16;

static inline api::PhaseState make_phase(u8 a, u8 b, u8 c) noexcept {
  api::PhaseState ps{};
  ps.a = a;
  ps.b = b;
  ps.c = c;
  return ps;
}

/*
 * 6-step table (two phases active, one floating).
 * State encoding: 0=float, 1=low, 2=high.
 *
 * Typical BLDC sequence (one common convention):
 * sector 0: A+ B-
 * sector 1: A+ C-
 * sector 2: B+ C-
 * sector 3: B+ A-
 * sector 4: C+ A-
 * sector 5: C+ B-
 */
static inline api::PhaseState phase_for_sector(u8 sector_0_5) noexcept {
  const u8 s = static_cast<u8>(sector_0_5 % 6U);

  switch (s) {
    case 0: return make_phase(2, 1, 0);
    case 1: return make_phase(2, 0, 1);
    case 2: return make_phase(0, 2, 1);
    case 3: return make_phase(1, 2, 0);
    case 4: return make_phase(1, 0, 2);
    default: return make_phase(0, 1, 2);
  }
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

  using api = inf_esc_core::loop::inner::pipeline::motor::api;

  if (!out_frame) {
    return;
  }

  api::ActuationFrame f{};

  // Safe default if any snapshot is missing: float all phases.
  if (!in || !s || !c) {
    f.mode = api::ActuationMode::phase_state;
    f.magnitude_q15 = 0;
    f.u.phase = api::PhaseState{0, 0, 0};
    f.flags = 0;
    *out_frame = f;
    return;
  }

  // Live magnitude is owned by the inner-loop prepared control snapshot.
  // Input snapshot is available for future gating/validation if desired.
  const api::PhaseState ps = inf_esc_core::loop::inner::pipeline::motor::scheme::phase_for_sector(s->sector_0_5);

  f.mode = api::ActuationMode::phase_state;
  f.magnitude_q15 = c->drive_q15;
  f.u.phase = ps;
  f.flags = 0;

  *out_frame = f;
}

} // extern "C"
