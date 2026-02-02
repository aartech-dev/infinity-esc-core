#pragma once
/*
 * @file api_motor.hpp
 * @brief Motor pipeline ABI contract for inner loop and motor scheme.
 *
 * Notes:
 * - ABI symbols are exported with extern "C" but use C++ types for safety.
 * - Core uses PhaseState mode for 6-step commutation.
 * - Engine may generate duty_abc_q15 directly (e.g. SVPWM/FOC) and bypass PhaseState.
 *
 * [placeholder-version: api_motor.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::api {

using base::u8;
using base::u16;
using base::u32;
using base::i16;

// -----------------------------
// Fixed-point conventions
// -----------------------------
struct Q15 {
  i16 v = 0;
};

// -----------------------------
// Snapshots (inner loop inputs)
// -----------------------------
struct InputSnapshot {
  // Driver request magnitude (live, every tick).
  // 0..32767 (Q15)
  Q15 throttle_q15{0};

  // Input/backend flags (live).
  u32 flags = 0;
};

struct SensorsSnapshot {
  // 6-step sector index (0..5). 0xFF means "invalid/unknown".
  u8 sector_6step = 0xFF;

  // Reserved for later.
  u8 reserved0 = 0;
  u16 reserved1 = 0;
};

struct ControlSnapshot {
  // Live magnitude (every tick).
  Q15 drive_q15{0};

  // Committed parameters that must change only at commit point.
  // Core may ignore these until advance logic is introduced.
  u16 advance_deg_q8 = 0;

  // Reserved for future fast-path control flags.
  u32 flags = 0;
};

// -----------------------------
// Actuation (scheme output)
// -----------------------------
enum class ActuationMode : u8 {
  phase_state = 0,
  duty_abc_q15 = 1
};

enum class PhaseDrive : u8 {
  floating = 0,
  high = 1,
  low = 2
};

struct PhaseState {
  PhaseDrive a = PhaseDrive::floating;
  PhaseDrive b = PhaseDrive::floating;
  PhaseDrive c = PhaseDrive::floating;
};

struct DutyABC {
  u16 a_q15 = 0;
  u16 b_q15 = 0;
  u16 c_q15 = 0;
};

struct ActuationFrame {
  ActuationMode mode = ActuationMode::phase_state;

  // PhaseState mode:
  PhaseState phase{};

  // DutyABC mode:
  DutyABC duty{};

  // Live magnitude (every tick).
  u16 magnitude_q15 = 0;

  // Flags produced by scheme.
  u32 flags = 0;
};

// -----------------------------
// Scheme ABI (called by inner loop)
// -----------------------------
extern "C" {

void inf_esc_core_motor_scheme_init() noexcept;

void inf_esc_core_motor_scheme_step(
    const InputSnapshot* in,
    const SensorsSnapshot* s,
    const ControlSnapshot* c,
    ActuationFrame* out) noexcept;

} // extern "C"

} // namespace inf_esc_core::loop::inner::pipeline::motor::api
