/*
 * @file test_motor_commutation_6step_advance.cpp
 *
 * Integration-style unit test for Engine 6step_advance model behaviour.
 * If Engine hooks are not selected in this build, the test exits successfully.
 *
 * [placeholder-version: test_motor_commutation_6step_advance.cpp v1]
 */

#include <cassert>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

namespace {

static inline motor_api::u8 phase_to_sector(const motor_api::PhaseState& phase) noexcept {
  const motor_api::PhaseDrive a = phase.a;
  const motor_api::PhaseDrive b = phase.b;
  const motor_api::PhaseDrive c = phase.c;

  if (a == motor_api::PhaseDrive::high &&
      b == motor_api::PhaseDrive::low &&
      c == motor_api::PhaseDrive::floating) {
    return 0u;
  }
  if (a == motor_api::PhaseDrive::high &&
      b == motor_api::PhaseDrive::floating &&
      c == motor_api::PhaseDrive::low) {
    return 1u;
  }
  if (a == motor_api::PhaseDrive::floating &&
      b == motor_api::PhaseDrive::high &&
      c == motor_api::PhaseDrive::low) {
    return 2u;
  }
  if (a == motor_api::PhaseDrive::low &&
      b == motor_api::PhaseDrive::high &&
      c == motor_api::PhaseDrive::floating) {
    return 3u;
  }
  if (a == motor_api::PhaseDrive::low &&
      b == motor_api::PhaseDrive::floating &&
      c == motor_api::PhaseDrive::high) {
    return 4u;
  }
  if (a == motor_api::PhaseDrive::floating &&
      b == motor_api::PhaseDrive::low &&
      c == motor_api::PhaseDrive::high) {
    return 5u;
  }

  assert(false && "Unexpected phase tuple.");
  return 0u;
}

static inline motor_api::ActuationFrame run_step(
    const motor_api::InputSnapshot& in,
    const motor_api::SensorsSnapshot& s,
    const motor_api::ControlSnapshot& c) noexcept {
  motor_api::ActuationFrame out{};
  motor_api::inf_esc_core_motor_scheme_step(&in, &s, &c, &out);
  return out;
}

static inline void assert_blend_ext_cleared(const motor_api::ActuationFrame& out) noexcept {
  assert((out.flags & motor_api::kActuationFlagBlendQ15Valid) == 0u);
  assert((out.flags & motor_api::kActuationFlagDutyAbcValid) == 0u);
  assert(out.blend_q15 == 0u);
  assert(out.duty_abc.a_q15 == 0u);
  assert(out.duty_abc.b_q15 == 0u);
  assert(out.duty_abc.c_q15 == 0u);
}

} // namespace

int main() {
  motor_api::InputSnapshot in{};
  motor_api::SensorsSnapshot s{};
  motor_api::ControlSnapshot c{};

  in.erpm_q16 = (40000u << 16);
  s.sector_0_5 = 0u;
  s.angle_valid = 0u;
  s.angle_q16 = 0u;
  c.comm_adv_q15 = 32767u;
  c.comm_adv_max_q15 = 32767u;
  c.comm_adv_min_erpm = 0u;
  c.comm_adv_gain_q15 = 0u;

  const motor_api::ActuationFrame detect = run_step(in, s, c);
  assert_blend_ext_cleared(detect);
  const motor_api::u8 detect_sector = phase_to_sector(detect.phase);
  const bool engine_scheme_active = (detect_sector != s.sector_0_5);
  if (!engine_scheme_active) {
    // Core-only build: commutation_6step (no advance runtime behaviour).
    return 0;
  }

  // 1) Threshold disables advance below comm_adv_min_erpm.
  in.erpm_q16 = (99u << 16);
  s.sector_0_5 = 0u;
  s.angle_valid = 1u;
  s.angle_q16 = 60000u; // LUT max region
  c.comm_adv_q15 = 32767u;
  c.comm_adv_max_q15 = 32767u;
  c.comm_adv_min_erpm = (100u << 16);
  c.comm_adv_gain_q15 = 0u;
  const motor_api::ActuationFrame below_th = run_step(in, s, c);
  assert_blend_ext_cleared(below_th);
  assert(phase_to_sector(below_th.phase) == 0u);

  // 2) Threshold enables advance at/above comm_adv_min_erpm.
  in.erpm_q16 = (100u << 16);
  const motor_api::ActuationFrame at_th = run_step(in, s, c);
  assert_blend_ext_cleared(at_th);
  assert(phase_to_sector(at_th.phase) == 5u);

  // 3) Runtime cap limits gain-produced advance (expected 2-step shift).
  in.erpm_q16 = (65535u << 16);
  s.sector_0_5 = 1u;
  s.angle_valid = 1u;
  s.angle_q16 = 60000u; // LUT max region
  c.comm_adv_q15 = 0u;
  c.comm_adv_max_q15 = 13107u; // ~2/5 -> 2 steps
  c.comm_adv_min_erpm = 0u;
  c.comm_adv_gain_q15 = 32767u;
  const motor_api::ActuationFrame capped = run_step(in, s, c);
  assert_blend_ext_cleared(capped);
  assert(phase_to_sector(capped.phase) == 3u);

  // 4) M2.4 input source routing:
  //    - angle_valid=1 uses angle_q16
  //    - angle_valid=0 falls back to erpm_q16
  in.erpm_q16 = (65535u << 16);
  s.sector_0_5 = 0u;
  c.comm_adv_q15 = 32767u;
  c.comm_adv_max_q15 = 32767u;
  c.comm_adv_min_erpm = 0u;
  c.comm_adv_gain_q15 = 0u;

  s.angle_valid = 1u;
  s.angle_q16 = 0u; // LUT low region
  const motor_api::ActuationFrame angle_path = run_step(in, s, c);
  assert_blend_ext_cleared(angle_path);
  const motor_api::u8 angle_sector = phase_to_sector(angle_path.phase);

  s.angle_valid = 0u;
  const motor_api::ActuationFrame erpm_path = run_step(in, s, c);
  assert_blend_ext_cleared(erpm_path);
  const motor_api::u8 erpm_sector = phase_to_sector(erpm_path.phase);
  assert(erpm_sector == 5u);

  // linear curve: both are full shift (5)
  // lut_eval curve: angle path is low-shape (0), erpm path is full shift (5)
  assert((angle_sector == 5u) || (angle_sector == 0u));
  if (angle_sector == 0u) {
    assert(erpm_sector != angle_sector);
  }

  return 0;
}
