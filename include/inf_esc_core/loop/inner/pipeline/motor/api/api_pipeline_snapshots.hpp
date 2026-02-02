#pragma once
/*
 * @file api_pipeline_snapshots.hpp
 * @brief Motor pipeline internal snapshots: Config (rulebook) and State (tick journal).
 *
 * Rules:
 * - PipelineConfigSnapshot is published by Outer (or a serialized producer) and read by Inner.
 * - PipelineStateSnapshot is tick-local only. It must not escape the inner loop or be stored.
 *
 * This header is POD-like and avoids the standard library.
 *
 * [placeholder-version: api_pipeline_snapshots.hpp v2]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/common/adc/api_adc_input.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::api {

  using base::u16;
  using base::u32;

  // Feature flags (PipelineConfigSnapshot::flags).
  static constexpr u32 kCfgFlagEnableTorqueShape = (1u << 0);
  static constexpr u32 kCfgFlagEnableBrakeIntent = (1u << 1);

  struct PipelineConfigSnapshot {
    // Flags for enabling/disabling features at runtime (Outer-controlled).
    // Defaults enable both shaping and brake intent.
    u32 flags = (kCfgFlagEnableTorqueShape | kCfgFlagEnableBrakeIntent);

    // Torque shaping config (raw ADC thresholds, platform-normalized).
    u16 vbus_start_raw = 0;
    u16 vbus_full_raw  = 4095;

    // Brake intent config (Q15 thresholds and ramp).
    u16 brake_drop_threshold_q15    = 2048;
    u16 brake_release_threshold_q15 = 1024;
    u16 brake_ramp_ticks            = 24;

    u16 _reserved0 = 0;
  };

  struct PipelineStateSnapshot {
    // Raw snapshots collected at the beginning of the tick.
    InputSnapshot    input{};
    SensorsSnapshot  sensors{};
    loop::common::adc::input::api::AdcInputSnapshot adc{};

    // Derived/control values (tick-local SSOT).
    ControlSnapshot  control{};
    u16 torque_limit_q15   = 32767;
    u16 brake_strength_q15 = 0;

    u32 flags = 0;
  };

  namespace detail {
    extern "C" {

    // Producer (serialized) publishes a new config view.
    void inf_esc_core_motor_pipeline_config_publish(const PipelineConfigSnapshot* cfg) noexcept;

    // Consumer acquires the active config pointer for the duration of the tick.
    const PipelineConfigSnapshot* inf_esc_core_motor_pipeline_config_acquire() noexcept;

    } // extern "C"
  } // namespace detail

  inline void pipeline_config_publish(const PipelineConfigSnapshot& cfg) noexcept {
    detail::inf_esc_core_motor_pipeline_config_publish(&cfg);
  }

  inline const PipelineConfigSnapshot* pipeline_config_acquire() noexcept {
    return detail::inf_esc_core_motor_pipeline_config_acquire();
  }

} // namespace inf_esc_core::loop::inner::pipeline::motor::api
