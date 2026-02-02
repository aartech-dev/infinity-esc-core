#pragma once
/*
 * @file api_motor.hpp
 * @brief Motor pipeline API: snapshots and motor scheme ABI.
 *
 * This header defines the typed snapshots consumed by the motor pipeline.
 * Actuation types (ActuationFrame, PhaseState, etc.) are defined in api_actuation.hpp.
 *
 * This header is intentionally minimal and avoids standard library includes.
 *
 * [placeholder-version: api_motor.hpp v4]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_actuation.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::api {

  using base::u8;
  using base::u16;
  using base::u32;

  struct InputSnapshot {
    u16 command_q15 = 0; // [0..32767] (Q15)
    u16 flags = 0;
  };

  struct SensorsSnapshot {
    u8 sector_0_5 = 0;   // [0..5] guaranteed by producer
    u8 flags = 0;
    u16 _reserved0 = 0;
  };

  struct ControlSnapshot {
    u16 drive_q15 = 0; // [0..32767]
    u16 flags = 0;
  };

  extern "C" {

  void inf_esc_core_motor_scheme_init() noexcept;

  void inf_esc_core_motor_scheme_step(
      const InputSnapshot* in,
      const SensorsSnapshot* s,
      const ControlSnapshot* c,
      ActuationFrame* out_frame) noexcept;

  } // extern "C"

} // namespace inf_esc_core::loop::inner::pipeline::motor::api
