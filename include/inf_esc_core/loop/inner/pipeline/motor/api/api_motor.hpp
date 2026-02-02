#pragma once
/*
 * @file api_motor.hpp
 * @brief Motor pipeline API: snapshots and motor scheme ABI.
 *
 * This header defines the typed snapshots consumed by the motor scheme.
 * Actuation types (ActuationFrame, PhaseState, etc.) are defined in api_actuation.hpp.
 *
 * This header is intentionally minimal and avoids standard library includes.
 *
 * [placeholder-version: api_motor.hpp v3]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_actuation.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::api {

  using base::u8;
  using base::u16;
  using base::u32;

  /**
   * @brief Input snapshot (already normalized by selected input backend).
   *
   * This is the only "upstream" input visible in Core motor pipeline.
   */
  struct InputSnapshot {
    u16 command_q15 = 0; // [0..32767] (Q15), 0=no drive, 1.0=max drive
    u16 flags = 0;
  };

  /**
   * @brief Fast sensors snapshot used by commutation schemes.
   *
   * Core 6-step uses only the precomputed sector. Engine may extend this.
   */
  struct SensorsSnapshot {
    u8 sector_0_5 = 0;   // [0..5] guaranteed by producer
    u8 flags = 0;
    u16 _reserved0 = 0;
  };

  /**
   * @brief Control snapshot prepared for the inner loop.
   *
   * Forward-only: drive_q15 is strictly [0..32767] (unsigned Q15).
   */
  struct ControlSnapshot {
    u16 drive_q15 = 0; // [0..32767]
    u16 flags = 0;
  };

  extern "C" {

  /**
   * @brief Initialize the selected motor commutation scheme.
   */
  void inf_esc_core_motor_scheme_init() noexcept;

  /**
   * @brief Execute one scheme step, producing a unified actuation frame.
   *
   * All pointers are typed snapshots. No void pointers are used.
   */
  void inf_esc_core_motor_scheme_step(
      const InputSnapshot* in,
      const SensorsSnapshot* s,
      const ControlSnapshot* c,
      ActuationFrame* out_frame) noexcept;

  } // extern "C"

} // namespace inf_esc_core::loop::inner::pipeline::motor::api
