#pragma once
/*
 * @file api_pipeline_config.hpp
 * @brief Shared pipeline config snapshot (rulebook) for all Inner pipelines.
 *
 * This is a single, shared config "rulebook" published by Outer and acquired by Inner
 * at tick start. Individual pipelines (motor, adc, etc.) read only their own section.
 *
 * Design goals:
 * - POD-like structs, no dynamic allocation, no standard library.
 * - Expensive derivations are precomputed on the publisher side (Outer).
 * - Inner consumes precomputed values with constant-time math (mul + clamp).
 *
 * [placeholder-version: api_pipeline_config.hpp v3]
 */

#include <inf_esc_core/base/types.hpp>

namespace inf_esc_core::loop::inner::pipeline::api {

    using base::u16;
    using base::u32;

    // Motor feature flags (PipelineConfigSnapshot::motor.flags).
    static constexpr u32 kMotorCfgFlagEnableTorqueShape = (1u << 0);
    static constexpr u32 kMotorCfgFlagEnableBrakeIntent = (1u << 1);
    static constexpr u32 kMotorCfgFlagEnableObserverConfig = (1u << 2);
    static constexpr u32 kMotorCfgFlagEnablePoweroffBrake = (1u << 3);

    struct MotorObserverConfig {
        float Rs = 0.100f;
        float Ld = 0.00006f;
        float Lq = 0.00006f;
        float Ke = 0.020f;
        float pole_pairs = 1.0f;

        float i_lpf_tau_s = 0.00005f;
        float emf_lpf_tau_s = 0.00005f;

        float pll_kp = 200.0f;
        float pll_ki = 2000.0f;

        float fe_min_hz = 0.0f;
        float fe_max_hz = 1500.0f;

        float vbus_min_enable = 3.0f;

        u32 _reserved0 = 0;
    };

    struct MotorConfig {
        // Defaults enable both shaping and brake intent.
        u32 flags = (kMotorCfgFlagEnableTorqueShape | kMotorCfgFlagEnableBrakeIntent);

        // Torque shaping (raw ADC thresholds, platform-normalized).
        // Publisher should precompute vbus_slope_q15 from (vbus_full_raw - vbus_start_raw).
        u16 vbus_start_raw  = 0;
        u16 vbus_full_raw   = 4095;
        u16 vbus_slope_q15  = 0;    // Precomputed: 32767 / (vbus_full_raw - vbus_start_raw)

        // Brake intent thresholds (Q15).
        u16 brake_drop_th_q15          = 2048;
        u16 brake_release_th_q15       = 1024;
        u16 brake_low_threshold_q15    = 512;
        u16 brake_high_threshold_q15   = 4096;

        // Brake ramp. Publisher should precompute brake_ramp_step_q15 from brake_ramp_ticks.
        u16 brake_ramp_ticks           = 24;
        u16 brake_ramp_step_q15        = 0;    // Precomputed: 32767 / brake_ramp_ticks

        // Power-off brake policy (vbus-based, independent of input).
        u16 poweroff_brake_enter_vbus_raw   = 0;
        u16 poweroff_brake_release_vbus_raw = 0;
        u16 poweroff_brake_strength_q15     = 0;
        u16 poweroff_brake_itotal_min_raw   = 0;

        MotorObserverConfig observer{};

        u32 _reserved0 = 0;
    };

    struct AdcConfig {
        // Reserved for ADC pipeline rulebook section (Engine may extend).
        u32 flags = 0;
        u16 _reserved0 = 0;
        u16 _reserved1 = 0;
        u16 _reserved2 = 0;
        u16 _reserved3 = 0;
    };

    struct PipelineConfigSnapshot {
        // Common flags for global pipeline behaviour (reserved).
        u32 flags = 0;

        MotorConfig motor{};
        AdcConfig   adc{};

        u32 _reserved0 = 0;
    };

    namespace detail {
        extern "C" {

        // Producer publishes a new config view.
        // NOTE: the symbol name is currently motor-oriented, but the payload is the shared pipeline config.
        void inf_esc_core_motor_pipeline_config_publish(const PipelineConfigSnapshot* cfg) noexcept;

        // Consumer acquires the active config pointer for the duration of the tick.
        const PipelineConfigSnapshot* inf_esc_core_motor_pipeline_config_acquire() noexcept;

        } // extern "C"
    } // namespace detail

    static constexpr u16 kMaxQ15 = 32767;

    static inline u16 clamp_q15_u16(u32 v) noexcept {
        return (v > static_cast<u32>(kMaxQ15)) ? kMaxQ15 : static_cast<u16>(v);
    }

    static inline u16 compute_slope_q15(u16 start_raw, u16 full_raw) noexcept {
        if (full_raw <= start_raw) {
            return 0;
        }
        const u16 denom = static_cast<u16>(full_raw - start_raw);
        if (denom == 0) {
            return 0;
        }
        const u16 s = static_cast<u16>(kMaxQ15 / denom);
        return (s == 0) ? 1 : s;
    }

    static inline u16 compute_step_q15_from_ticks(u16 ticks) noexcept {
        const u16 t = (ticks == 0) ? 1 : ticks;
        const u16 s = static_cast<u16>(kMaxQ15 / t);
        return (s == 0) ? 1 : s;
    }

    inline void pipeline_config_publish(const PipelineConfigSnapshot& in_cfg) noexcept {
        PipelineConfigSnapshot cfg = in_cfg;

        // Precompute motor slope if not set.
        if (cfg.motor.vbus_slope_q15 == 0) {
            cfg.motor.vbus_slope_q15 = compute_slope_q15(cfg.motor.vbus_start_raw, cfg.motor.vbus_full_raw);
        }

        // Precompute brake ramp step if not set.
        if (cfg.motor.brake_ramp_step_q15 == 0) {
            cfg.motor.brake_ramp_step_q15 = compute_step_q15_from_ticks(cfg.motor.brake_ramp_ticks);
        }

        detail::inf_esc_core_motor_pipeline_config_publish(&cfg);
    }

    inline const PipelineConfigSnapshot* pipeline_config_acquire() noexcept {
        return detail::inf_esc_core_motor_pipeline_config_acquire();
    }

} // namespace inf_esc_core::loop::inner::pipeline::api
