#pragma once
/*
 * @file api_motor.hpp
 * @brief Motor pipeline API: snapshots, actuation, and motor scheme ABI.
 *
 * This header is intentionally minimal and avoids standard library includes.
 *
 * [placeholder-version: api_motor.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::api {

using base::u8;
using base::u16;
using base::u32;
using base::i16;

/**
 * @brief Compact per-phase state for 3-phase BLDC commutation.
 *
 * Encoding: 2 bits per phase
 * - 0: float
 * - 1: low
 * - 2: high
 */
struct PhaseState {
  u8 a = 0;
  u8 b = 0;
  u8 c = 0;
};

enum class ActuationMode : u8 {
  phase_state = 0,
  duty_abc_q15 = 1,
};

/**
 * @brief Output of motor scheme and optional modulation stages.
 *
 * magnitude_q15 is typically a live value (tick-level).
 * The selected mode defines which union payload is valid.
 */
struct ActuationFrame {
  ActuationMode mode = ActuationMode::phase_state;

  u16 magnitude_q15 = 0;
  u16 reserved0 = 0;

  union {
    PhaseState phase;
    struct {
      u16 duty_a_q15;
      u16 duty_b_q15;
      u16 duty_c_q15;
    } duty;
  } u;

  u32 flags = 0;
};

/**
 * @brief Input snapshot (already normalized by selected input backend).
 */
struct InputSnapshot {
  u16 throttle_q15 = 0;
  u16 reserved0 = 0;
  u32 flags = 0;
};

/**
 * @brief Fast sensors snapshot used by commutation schemes.
 *
 * For Core 6-step, sector_0_5 is the only mandatory field.
 */
struct SensorsSnapshot {
  u8  sector_0_5 = 0;
  u8  reserved0 = 0;
  u16 reserved1 = 0;

  u32 flags = 0;
};

/**
 * @brief Control snapshot prepared for the inner loop.
 *
 * drive_q15 is the live magnitude that must react immediately (tick-level).
 * The rest are placeholders for committed parameters (advance, ramps, etc.).
 */
struct ControlSnapshot {
  u16 drive_q15 = 0;
  u16 reserved0 = 0;

  i16 advance_deg = 0;
  i16 reserved1 = 0;

  u32 flags = 0;
};

extern "C" {

/**
 * @brief Initialize the selected motor scheme.
 */
void inf_esc_core_motor_scheme_init() noexcept;

/**
 * @brief One deterministic step of the selected motor scheme.
 *
 * Must not allocate, must be real-time safe, and must not call slow services.
 */
void inf_esc_core_motor_scheme_step(
    const InputSnapshot* in,
    const SensorsSnapshot* s,
    const ControlSnapshot* c,
    ActuationFrame* out_frame) noexcept;

} // extern "C"

} // namespace inf_esc_core::loop::inner::pipeline::motor::api
