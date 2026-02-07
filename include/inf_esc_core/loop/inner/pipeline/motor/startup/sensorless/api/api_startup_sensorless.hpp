#pragma once
/*
 * @file api_startup_sensorless.hpp
 * @brief Sensorless startup module API (Core).
 *
 * This module is selected compile-time and provides a deterministic
 * startup path until sensorless feedback is reliable.
 *
 * [placeholder-version: api_startup_sensorless.hpp v1]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/common/adc/input/api_adc_input.hpp>
#include <inf_esc_core/loop/inner/pipeline/api/api_pipeline_config.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_actuation.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>

#ifndef INF_ESC_STARTUP_VOLT_V
#define INF_ESC_STARTUP_VOLT_V 1.8f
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

  static constexpr float kStartupVoltV = static_cast<float>(INF_ESC_STARTUP_VOLT_V);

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

  } // extern "C"

} // namespace inf_esc_core::loop::inner::pipeline::motor::startup::sensorless::api
