#pragma once
/*
 * @file api_pipeline_snapshots.hpp
 * @brief Motor pipeline snapshots: shared Config (rulebook), tick-local State (journal), and Persistent (history).
 *
 * Rules:
 * - PipelineConfigSnapshot is the shared rulebook for all Inner pipelines. It is published by Outer and acquired by Inner.
 * - PipelineStateSnapshot is tick-local only. It must not escape the inner loop or be stored.
 * - PipelinePersistentState lives across ticks and is owned by the motor pipeline instance.
 *
 * This header is POD-like and avoids the standard library.
 *
 * [placeholder-version: api_pipeline_snapshots.hpp v7]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/inner/pipeline/api/api_pipeline_config.hpp>
#include <inf_esc_core/loop/common/adc/input/api_adc_input.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>

namespace inf_esc_core::loop::inner::pipeline::motor::api {

    using base::u16;
    using base::u32;

    // Re-export shared config snapshot type for motor pipeline convenience.
    using PipelineConfigSnapshot = inf_esc_core::loop::inner::pipeline::api::PipelineConfigSnapshot;

    // Re-export motor feature flags.
    static constexpr u32 kCfgFlagEnableTorqueShape = inf_esc_core::loop::inner::pipeline::api::kMotorCfgFlagEnableTorqueShape;
    static constexpr u32 kCfgFlagEnableBrakeIntent = inf_esc_core::loop::inner::pipeline::api::kMotorCfgFlagEnableBrakeIntent;
    static constexpr u32 kCfgFlagEnableObserverConfig = inf_esc_core::loop::inner::pipeline::api::kMotorCfgFlagEnableObserverConfig;
    static constexpr u32 kCfgFlagEnablePoweroffBrake = inf_esc_core::loop::inner::pipeline::api::kMotorCfgFlagEnablePoweroffBrake;

    struct PipelinePersistentState {
        u16 brake_prev_command_q15 = 0;
        u16 brake_filtered_command_q15 = 0;
        u16 brake_ramp_state_q15 = 0;
        u16 torque_limit_prev_q15 = 32767;

        u16 poweroff_brake_active = 0;
        u16 poweroff_enter_counter = 0;
        u16 poweroff_release_counter = 0;
        u16 poweroff_hold_counter = 0;
        u16 poweroff_prev_vbus_raw = 0;
        u16 poweroff_prev_valid = 0;
        u16 poweroff_drop_counter = 0;
        u16 poweroff_brake_ramp_q15 = 0;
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

        // Startup status (tick-local).
        u8 startup_sensorless_state = 0;
        u8 startup_sensorless_active = 0;
        u8 startup_sensorless_handoff_ready = 0;
        u8 _reserved1 = 0;
        u32 startup_sensorless_flags = 0;

        u32 flags = 0;
    };

    inline void pipeline_config_publish(const PipelineConfigSnapshot& cfg) noexcept {
        inf_esc_core::loop::inner::pipeline::api::pipeline_config_publish(cfg);
    }

    inline const PipelineConfigSnapshot* pipeline_config_acquire() noexcept {
        return inf_esc_core::loop::inner::pipeline::api::pipeline_config_acquire();
    }

} // namespace inf_esc_core::loop::inner::pipeline::motor::api
