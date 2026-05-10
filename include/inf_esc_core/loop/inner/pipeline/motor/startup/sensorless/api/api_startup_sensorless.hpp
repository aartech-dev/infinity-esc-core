#pragma once
/**
 * @file api_startup_sensorless.hpp
 * @brief Sensorless startup module API (Core).
 *
 * This module is selected compile-time and provides a deterministic
 * startup path until sensorless feedback is reliable. The state machine
 * is idle -> align -> open_loop -> bemf_lock -> handoff. Once handoff is
 * reached, status::startup_sensorless_handoff_ready latches at 1 and
 * stays there until init() is called again — callers do not need to
 * react within a single tick.
 *
 * Concurrency: single producer (inner loop). Backend TUs hold static
 * runtime state and must be reset explicitly via init() between runs.
 *
 * Idle threshold for the drive command: drive_q15 strictly below
 * kStartupSensorlessIdleDriveQ15 (and an absolute zero command_q15)
 * trigger an idle reset. A small positive drive_q15 transient (a PI
 * glitch) keeps the state machine running.
 *
 * [placeholder-version: api_startup_sensorless.hpp v2]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/common/adc/input/api_adc_input.hpp>
#include <inf_esc_core/loop/inner/pipeline/api/api_pipeline_config.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_actuation.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>

#ifndef INF_ESC_STARTUP_VOLT_V
#define INF_ESC_STARTUP_VOLT_V 1.8f
#endif

#ifndef INF_ESC_STARTUP_IDLE_DRIVE_Q15
#define INF_ESC_STARTUP_IDLE_DRIVE_Q15 100u
#endif

namespace inf_esc_core::loop::inner::pipeline::motor::startup::sensorless::api {

  using base::u8;
  using base::u16;
  using base::u32;
  using motor::api::ActuationFrame;
  using motor::api::ControlSnapshot;
  using motor::api::InputSnapshot;
  using motor::api::SensorsSnapshot;
  using inf_esc_core::loop::common::adc::input::api::AdcInputSnapshot;
  using inf_esc_core::loop::inner::pipeline::api::MotorStartupSensorlessConfig;

  enum class StartupSensorlessState : u8 {
    idle = 0,
    align = 1,
    open_loop = 2,
    bemf_lock = 3,
    handoff = 4
  };

  struct StartupSensorlessStatus {
    StartupSensorlessState state = StartupSensorlessState::idle;
    u8 startup_sensorless_active = 0;
    u8 startup_sensorless_handoff_ready = 0;
    u8 _reserved0 = 0;
    u32 startup_sensorless_flags = 0;
  };

  static_assert(sizeof(StartupSensorlessStatus) == 8,
      "StartupSensorlessStatus ABI size must be exactly 8 bytes; bump rev symbol on intentional change");
  static_assert(alignof(StartupSensorlessStatus) == 4,
      "StartupSensorlessStatus must be 4-byte aligned to match wire layout");

  static constexpr float kStartupVoltV = static_cast<float>(INF_ESC_STARTUP_VOLT_V);
  static constexpr u16 kStartupSensorlessIdleDriveQ15 =
      static_cast<u16>(INF_ESC_STARTUP_IDLE_DRIVE_Q15);

  extern "C" {

  void inf_esc_core_motor_startup_sensorless_api_rev_1() noexcept;

  void inf_esc_core_motor_startup_sensorless_init() noexcept;

  void inf_esc_core_motor_startup_sensorless_tick(
      const MotorStartupSensorlessConfig* cfg,
      const InputSnapshot* in,
      const SensorsSnapshot* s,
      const ControlSnapshot* c,
      const AdcInputSnapshot* adc,
      ActuationFrame* out_frame,
      StartupSensorlessStatus* out_status) noexcept;

  // External motor scheme step ABI (provided by the selected commutation
  // backend). Declared here so the startup TU can pin its symbols at link
  // time and a missing backend fails to link instead of producing UB.
  void inf_esc_core_motor_scheme_init() noexcept;
  void inf_esc_core_motor_scheme_step(
      const InputSnapshot* in,
      const SensorsSnapshot* s,
      const ControlSnapshot* c,
      ActuationFrame* out_frame) noexcept;

  } // extern "C"

  inline void init() noexcept {
    // Linker-pinned revision gates: invoking the noexcept rev_1 symbol and
    // the scheme_init symbol force them to be required at link time even
    // with aggressive LTO/DCE. A missing or mismatched backend fails to
    // link instead of producing UB at runtime.
    inf_esc_core_motor_startup_sensorless_api_rev_1();
    inf_esc_core_motor_scheme_init();
    inf_esc_core_motor_startup_sensorless_init();
  }

  inline void tick(
      const MotorStartupSensorlessConfig& cfg,
      const InputSnapshot& in,
      const SensorsSnapshot* s,
      const ControlSnapshot& c,
      const AdcInputSnapshot* adc,
      ActuationFrame& out_frame,
      StartupSensorlessStatus& out_status) noexcept {
    inf_esc_core_motor_startup_sensorless_tick(
        &cfg, &in, s, &c, adc, &out_frame, &out_status);
  }

} // namespace inf_esc_core::loop::inner::pipeline::motor::startup::sensorless::api
