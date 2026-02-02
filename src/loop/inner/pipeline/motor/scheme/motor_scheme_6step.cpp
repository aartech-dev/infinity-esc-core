/*
 * @file motor_scheme_6step.cpp
 * @brief Core 6-step commutation scheme producing ActuationFrame (PhaseState mode).
 *
 * Safety defaults:
 * - If sector is invalid or magnitude is zero, output floats all phases.
 *
 * Live path:
 * - ControlSnapshot::drive_q15 is treated as live every tick.
 *
 * [placeholder-version: motor_scheme_6step.cpp v3]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>

namespace {

namespace api = inf_esc_core::loop::inner::pipeline::motor::api;

static inline api::PhaseState float_all() noexcept {
  api::PhaseState ps{};
  ps.a = api::PhaseDrive::floating;
  ps.b = api::PhaseDrive::floating;
  ps.c = api::PhaseDrive::floating;
  return ps;
}

static inline api::PhaseState sector_to_phase_state(api::u8 sector) noexcept {
  // 6-step standard table (A,B,C):
  // 0: A+ B- C float
  // 1: A+ C- B float
  // 2: B+ C- A float
  // 3: B+ A- C float
  // 4: C+ A- B float
  // 5: C+ B- A float
  api::PhaseState ps = float_all();

  switch (sector) {
    case 0:
      ps.a = api::PhaseDrive::high;
      ps.b = api::PhaseDrive::low;
      ps.c = api::PhaseDrive::floating;
      break;
    case 1:
      ps.a = api::PhaseDrive::high;
      ps.c = api::PhaseDrive::low;
      ps.b = api::PhaseDrive::floating;
      break;
    case 2:
      ps.b = api::PhaseDrive::high;
      ps.c = api::PhaseDrive::low;
      ps.a = api::PhaseDrive::floating;
      break;
    case 3:
      ps.b = api::PhaseDrive::high;
      ps.a = api::PhaseDrive::low;
      ps.c = api::PhaseDrive::floating;
      break;
    case 4:
      ps.c = api::PhaseDrive::high;
      ps.a = api::PhaseDrive::low;
      ps.b = api::PhaseDrive::floating;
      break;
    case 5:
      ps.c = api::PhaseDrive::high;
      ps.b = api::PhaseDrive::low;
      ps.a = api::PhaseDrive::floating;
      break;
    default:
      break;
  }

  return ps;
}

static inline api::u16 clamp_q15_nonneg(api::i16 v) noexcept {
  if (v <= 0) return 0;
  if (v >= 32767) return 32767;
  return static_cast<api::u16>(v);
}

} // namespace

extern "C" {

void inf_esc_core_motor_scheme_init() noexcept {
  // No persistent state in Core 6-step scheme yet.
}

void inf_esc_core_motor_scheme_step(
    const api::InputSnapshot* in,
    const api::SensorsSnapshot* s,
    const api::ControlSnapshot* c,
    api::ActuationFrame* out) noexcept {

  if (!out) return;

  // Default safe output.
  out->mode = api::ActuationMode::phase_state;
  out->phase = float_all();
  out->duty = {};
  out->magnitude_q15 = 0;
  out->flags = 0;

  if (!in || !s || !c) {
    out->flags |= 0x00000001u; // null snapshot pointer(s)
    return;
  }

  // Live magnitude (every tick).
  const api::u16 mag = clamp_q15_nonneg(c->drive_q15.v);
  out->magnitude_q15 = mag;

  // If no drive requested, keep floats (safe).
  if (mag == 0) {
    return;
  }

  // Validate sector.
  const api::u8 sector = s->sector_6step;
  if (sector > 5) {
    out->flags |= 0x00000002u; // invalid sector
    out->phase = float_all();
    return;
  }

  // Produce PhaseState for this sector.
  out->phase = sector_to_phase_state(sector);

  // Optionally, propagate input flags for diagnostics (upper bits reserved for now).
  out->flags |= (in->flags & 0xFFFF0000u);
}

} // extern "C"
