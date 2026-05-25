/**
 * @file commutation_6step.cpp
 * @brief Core 6-step commutation scheme producing PhaseState only.
 *
 * Selected at compile time. Minimal, deterministic, stateless. May be
 * overridden by an external commutation provider via
 * inf_esc_extend_motor_scheme_selection; in that case this TU is replaced
 * entirely. When kept, it is the active commutation backend.
 *
 * Contract:
 * - The scheme decides PhaseState from SensorsSnapshot.sector_0_5.
 * - It does NOT compute duties and does NOT implement braking; the
 *   modulation layer maps drive and brake intent into duty and mode.
 * - It does NOT raise any ActuationFrame extension flags. apply_actuation
 *   never sees per-phase data from this TU.
 *
 * Safety:
 * - sector_0_5 is documented as [0..5] but the type is u8. Any value
 *   outside that range is treated as a contract violation: the output
 *   is forced to all-phases-floating so the H-bridge does not actively
 *   drive current into a misindexed sector. This is a hard requirement —
 *   misindexed energisation can damage hardware.
 *
 * Hot path:
 * - Single function call, one switch-case on sector, one assignment to
 *   *out_frame. The compiler lowers the switch into a jump table on
 *   GCC/Clang, so the steady-state cost is in the order of tens of cycles
 *   on Cortex-M4.
 *
 * [placeholder-version: commutation_6step.cpp v6]
 */

#include <inf_esc_core/init_registry/api_init_registry.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

#if defined(__GNUC__) || defined(__clang__)
#define INF_ESC_HOT_INLINE inline __attribute__((always_inline))
#else
#define INF_ESC_HOT_INLINE inline
#endif

namespace inf_esc_core::loop::inner::pipeline::motor::commutation {

namespace {

INF_ESC_HOT_INLINE motor_api::PhaseState make_phase(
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

INF_ESC_HOT_INLINE motor_api::PhaseState all_floating() noexcept {
  return make_phase(motor_api::PhaseDrive::floating,
                    motor_api::PhaseDrive::floating,
                    motor_api::PhaseDrive::floating);
}

/*
 * 6-step table (two phases active, one floating):
 *   sector 0: A+ B-
 *   sector 1: A+ C-
 *   sector 2: B+ C-
 *   sector 3: B+ A-
 *   sector 4: C+ A-
 *   sector 5: C+ B-
 *
 * Out-of-range sectors fall through to all-floating (safety).
 */
INF_ESC_HOT_INLINE motor_api::PhaseState phase_for_sector(motor_api::u8 sector_0_5) noexcept {
  switch (sector_0_5) {
    case 0: return make_phase(motor_api::PhaseDrive::high,     motor_api::PhaseDrive::low,      motor_api::PhaseDrive::floating);
    case 1: return make_phase(motor_api::PhaseDrive::high,     motor_api::PhaseDrive::floating, motor_api::PhaseDrive::low);
    case 2: return make_phase(motor_api::PhaseDrive::floating, motor_api::PhaseDrive::high,     motor_api::PhaseDrive::low);
    case 3: return make_phase(motor_api::PhaseDrive::low,      motor_api::PhaseDrive::high,     motor_api::PhaseDrive::floating);
    case 4: return make_phase(motor_api::PhaseDrive::low,      motor_api::PhaseDrive::floating, motor_api::PhaseDrive::high);
    case 5: return make_phase(motor_api::PhaseDrive::floating, motor_api::PhaseDrive::low,      motor_api::PhaseDrive::high);
    default:
      // Safety: out-of-range sectors must NOT energise the motor.
      return all_floating();
  }
}

} // namespace

} // namespace inf_esc_core::loop::inner::pipeline::motor::commutation

extern "C" {

void inf_esc_core_motor_scheme_api_rev_1() noexcept {}

void inf_esc_core_motor_scheme_init() noexcept {
  // No persistent state in Core 6-step commutation.
}

void inf_esc_core_motor_scheme_step(
    const motor_api::InputSnapshot* /*in*/,
    const motor_api::SensorsSnapshot* s,
    const motor_api::ControlSnapshot* /*c*/,
    motor_api::ActuationFrame* out_frame) noexcept {

  if (!out_frame) {
    return;
  }

  // Reset the frame to the documented baseline in one assignment. Default
  // construction sets mode=floating, all phases=floating, duty=0, flags=0,
  // and zeros the extension payload — exactly the safe baseline. Writing
  // it once into *out_frame avoids the redundant local-then-copy pattern.
  *out_frame = motor_api::ActuationFrame{};

  if (!s) {
    // No sensor data: leave the safe baseline in place.
    return;
  }

  // Phase pattern is the only field this TU sets. Modulation will overlay
  // mode and duty later in the same tick.
  out_frame->phase = inf_esc_core::loop::inner::pipeline::motor::commutation::phase_for_sector(s->sector_0_5);
}

} // extern "C"

// v2.1.0 Phase 3.B-tail: motor_scheme_init migrated into init_list_v2.
// Priority 40 = runs before motor_pipeline (default 50). Capability
// atom 0x5001 lets outer-loop / introspection ask "is commutation
// scheme active?" without name-string lookup. Idempotent — also
// called lazily by motor_pipeline's startup_api::init() on first tick.
namespace {
::inf_esc_core::init_registry::InitStatus motor_scheme_init_v2() noexcept {
    inf_esc_core_motor_scheme_init();
    return ::inf_esc_core::init_registry::InitStatus::kOk;
}
}  // namespace

INF_ESC_REGISTER_INIT_V2_PRIO(
    motor_scheme_6step_core,
    &motor_scheme_init_v2,
    nullptr,
    ::inf_esc_core::init_registry::EntryKind::kCoreInit,
    /* capability_atom_id */ 0x5001u,
    /* exec_priority      */ 40u);
