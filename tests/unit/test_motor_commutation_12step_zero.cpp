/*
 * @file test_motor_commutation_12step_zero.cpp
 *
 * Integration-style unit test for Engine 12step_zero model behaviour.
 * If Engine 12step_zero hook is not selected in this build, the test exits
 * successfully.
 *
 * [placeholder-version: test_motor_commutation_12step_zero.cpp v3]
 */

#include <cassert>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

namespace {

static inline bool is_zero_floating(const motor_api::PhaseState& phase) noexcept {
  return (phase.a == motor_api::PhaseDrive::floating) &&
         (phase.b == motor_api::PhaseDrive::floating) &&
         (phase.c == motor_api::PhaseDrive::floating);
}

static inline bool is_zero_short(const motor_api::PhaseState& phase) noexcept {
  return (phase.a == motor_api::PhaseDrive::low) &&
         (phase.b == motor_api::PhaseDrive::low) &&
         (phase.c == motor_api::PhaseDrive::low);
}

static inline bool is_zero_step(const motor_api::PhaseState& phase) noexcept {
  return is_zero_floating(phase) || is_zero_short(phase);
}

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

static inline void assert_blend_ext_cleared(const motor_api::ActuationFrame& out) noexcept {
  assert((out.flags & motor_api::kActuationFlagBlendQ15Valid) == 0u);
  assert((out.flags & motor_api::kActuationFlagDutyAbcValid) == 0u);
  assert(out.blend_q15 == 0u);
  assert(out.duty_abc.a_q15 == 0u);
  assert(out.duty_abc.b_q15 == 0u);
  assert(out.duty_abc.c_q15 == 0u);
}

static inline motor_api::ActuationFrame run_step(
    const motor_api::InputSnapshot& in,
    const motor_api::SensorsSnapshot& s,
    const motor_api::ControlSnapshot& c) noexcept {
  motor_api::ActuationFrame out{};
  motor_api::inf_esc_core_motor_scheme_step(&in, &s, &c, &out);
  return out;
}

} // namespace

int main() {
  motor_api::InputSnapshot in{};
  motor_api::SensorsSnapshot s{};
  motor_api::ControlSnapshot c{};

  s.sector_0_5 = 0u;

  motor_api::inf_esc_core_motor_scheme_init();
  const motor_api::ActuationFrame first = run_step(in, s, c);
  const motor_api::ActuationFrame second = run_step(in, s, c);
  assert_blend_ext_cleared(first);
  assert_blend_ext_cleared(second);

  // Non-12step_zero builds (for example Core 6-step or Engine 6step_advance)
  // do not interleave a dedicated zero vector on the second call.
  if (!is_zero_step(second.phase)) {
    return 0;
  }

  const bool zero_mode_short = is_zero_short(second.phase);

  assert(!is_zero_step(first.phase));
  assert(phase_to_sector(first.phase) == 0u);

  // Sequence for M3.2 baseline:
  // active(sector 0) -> zero -> active(sector 0) -> zero -> active(sector 1)
  const motor_api::ActuationFrame third = run_step(in, s, c);
  assert_blend_ext_cleared(third);
  assert(!is_zero_step(third.phase));
  assert(phase_to_sector(third.phase) == 0u);

  s.sector_0_5 = 1u;
  const motor_api::ActuationFrame fourth = run_step(in, s, c);
  assert_blend_ext_cleared(fourth);
  assert(is_zero_step(fourth.phase));
  if (zero_mode_short) {
    assert(is_zero_short(fourth.phase));
  } else {
    assert(is_zero_floating(fourth.phase));
  }

  const motor_api::ActuationFrame fifth = run_step(in, s, c);
  assert_blend_ext_cleared(fifth);
  assert(!is_zero_step(fifth.phase));
  assert(phase_to_sector(fifth.phase) == 1u);

  // M3.3: min_eRPM gate disables zero steps below threshold.
  motor_api::inf_esc_core_motor_scheme_init();
  s.sector_0_5 = 0u;
  in.erpm_q16 = (99u << 16);
  c = {};
  c.comm_zero_ratio_q15 = 32767u;
  c.comm_zero_min_erpm = (100u << 16);
  c.comm_zero_ramp_q15 = 0u;

  for (motor_api::u8 i = 0u; i < 4u; ++i) {
    const motor_api::ActuationFrame below = run_step(in, s, c);
    assert_blend_ext_cleared(below);
    assert(!is_zero_step(below.phase));
  }

  // At/above threshold the requested zero ratio becomes active.
  in.erpm_q16 = (100u << 16);
  const motor_api::ActuationFrame at_th_1 = run_step(in, s, c);
  const motor_api::ActuationFrame at_th_2 = run_step(in, s, c);
  assert_blend_ext_cleared(at_th_1);
  assert_blend_ext_cleared(at_th_2);
  assert(is_zero_step(at_th_1.phase) || is_zero_step(at_th_2.phase));

  // M3.3: ramp controls how quickly zero ratio is applied.
  // Slow ramp: no zero steps in early ticks.
  motor_api::inf_esc_core_motor_scheme_init();
  in.erpm_q16 = (200u << 16);
  c = {};
  c.comm_zero_ratio_q15 = 32767u;
  c.comm_zero_min_erpm = 0u;
  c.comm_zero_ramp_q15 = 256u;

  bool saw_zero_early = false;
  for (motor_api::u8 i = 0u; i < 8u; ++i) {
    const motor_api::ActuationFrame slow = run_step(in, s, c);
    assert_blend_ext_cleared(slow);
    saw_zero_early = saw_zero_early || is_zero_step(slow.phase);
  }
  assert(!saw_zero_early);

  // Fast ramp: zero step appears quickly.
  motor_api::inf_esc_core_motor_scheme_init();
  c.comm_zero_ramp_q15 = 32767u;
  const motor_api::ActuationFrame fast_1 = run_step(in, s, c);
  const motor_api::ActuationFrame fast_2 = run_step(in, s, c);
  assert_blend_ext_cleared(fast_1);
  assert_blend_ext_cleared(fast_2);
  assert(is_zero_step(fast_1.phase) || is_zero_step(fast_2.phase));

  return 0;
}
