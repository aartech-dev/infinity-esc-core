#pragma once
/**
 * @file api_motor.hpp
 * @brief Motor pipeline API: snapshots and motor scheme ABI (Core).
 *
 * Defines the typed snapshots consumed by the motor pipeline (Input,
 * Sensors, Control) and the unified motor scheme ABI that the selected
 * commutation backend provides. Actuation types (ActuationFrame,
 * PhaseState, DutyAbcQ15) live in api_actuation.hpp.
 *
 * Concurrency: single producer (the inner loop). Snapshots are filled
 * once per tick and consumed within the same tick; do not retain across
 * tick boundaries.
 *
 * Hot path: the motor scheme step runs every inner-loop tick. Wire
 * layouts of the snapshot structs are locked by the static_asserts.
 *
 * Intentionally minimal and avoids standard library includes.
 *
 * [placeholder-version: api_motor.hpp v10]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_actuation.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::api {

  using base::u8;
  using base::u16;
  using base::u32;

  static constexpr u16 kControlFlagMotorRunBlocked = (1u << 0);
  static constexpr u16 kControlFlagPoweroffActive = (1u << 1);

  struct InputSnapshot {
    u16 command_q15 = 0; // [0..32767] (Q15)
    u16 flags = 0;
    // Electrical RPM in Q16.16 format (erpm << 16).
    // Producers may return 0 when no speed estimate is available.
    u32 erpm_q16 = 0;
  };

  static_assert(sizeof(InputSnapshot) == 8,
      "InputSnapshot ABI size must be 8 bytes; bump rev symbol on intentional change");
  static_assert(alignof(InputSnapshot) == 4,
      "InputSnapshot must be 4-byte aligned to match wire layout");

  struct SensorsSnapshot {
    u8 sector_0_5 = 0;   // [0..5] guaranteed by producer
    u8 flags = 0;
    u16 angle_q16 = 0;   // Electrical angle [0..65535] where 65536 maps to 2*pi
    u8 angle_valid = 0;  // 1 when angle_q16 is available and valid for this tick
    u8 _reserved0 = 0;
  };

  static_assert(sizeof(SensorsSnapshot) == 6,
      "SensorsSnapshot ABI size must be 6 bytes; bump rev symbol on intentional change");
  static_assert(alignof(SensorsSnapshot) == 2,
      "SensorsSnapshot must be 2-byte aligned to match wire layout");

  struct ControlSnapshot {
    u16 drive_q15 = 0; // [0..32767]
    u16 flags = 0;
    // Optional commutation advance runtime parameters (external consumers).
    u16 comm_adv_q15 = 0;      // Base advance Q15
    u16 comm_adv_max_q15 = 0;  // Cap Q15
    u32 comm_adv_min_erpm = 0; // Q16.16 threshold
    u16 comm_adv_gain_q15 = 0; // Gain Q15
    // Optional zero-dwell commutation runtime parameters (external consumers).
    u16 comm_zero_ratio_q15 = 0;   // Zero dwell ratio Q15
    u32 comm_zero_min_erpm = 0;    // Q16.16 enable threshold
    u16 comm_zero_ramp_q15 = 0;    // Per-tick ramp step Q15
    // Optional commutation blend runtime parameters (external consumers).
    u16 comm_blend_q15 = 0;        // Blend strength Q15
    u32 comm_blend_min_erpm = 0;   // Q16.16 enable threshold
    u16 comm_blend_lut_sel = 0;    // LUT profile selector
    u16 _reserved0 = 0;
  };

  extern "C" {

  void inf_esc_core_motor_scheme_api_rev_1() noexcept;

  void inf_esc_core_motor_scheme_init() noexcept;

  void inf_esc_core_motor_scheme_step(
      const InputSnapshot* in,
      const SensorsSnapshot* s,
      const ControlSnapshot* c,
      ActuationFrame* out_frame) noexcept;

  } // extern "C"

  inline void scheme_init() noexcept {
      // Linker-pinned revision gate: invoking the noexcept rev_1 symbol
      // forces it to be required at link time even with aggressive LTO/DCE.
      // A missing or mismatched commutation backend fails to link instead
      // of producing UB at runtime.
      inf_esc_core_motor_scheme_api_rev_1();
      inf_esc_core_motor_scheme_init();
  }

} // namespace inf_esc_core::loop::inner::pipeline::motor::api
