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
 * [placeholder-version: api_pipeline_config.hpp v10]
 */

#include <inf_esc_core/base/types.hpp>

#ifndef INF_ESC_STARTUP_VOLT_V
#define INF_ESC_STARTUP_VOLT_V 1.8f
#endif

namespace inf_esc_core::loop::inner::pipeline::api {

    using base::u16;
    using base::u32;

    // Motor feature flags (PipelineConfigSnapshot::motor.flags).
    static constexpr u32 kMotorCfgFlagEnableTorqueShape = (1u << 0);
    static constexpr u32 kMotorCfgFlagEnableBrakeIntent = (1u << 1);
    static constexpr u32 kMotorCfgFlagEnableObserverConfig = (1u << 2);
    static constexpr u32 kMotorCfgFlagEnablePoweroffBrake = (1u << 3);

    // Engine-facing brake profile table limits and flags.
    static constexpr u16 kMotorBrakeProfileCapacity = 4;
    static constexpr u16 kMotorBrakeProfileFlagEnableDriverBrake = (1u << 0);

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

    static constexpr u32 kStartupSensorlessFlagEnable = (1u << 0);

    struct MotorStartupSensorlessConfig {
        u32 startup_sensorless_flags = 0;

        u16 startup_sensorless_align_ticks = 0;
        u16 startup_sensorless_align_duty_q15 = 0;
        u16 startup_sensorless_ramp_steps = 0;
        u16 startup_sensorless_duty_start_q15 = 0;
        u16 startup_sensorless_duty_end_q15 = 0;
        u16 startup_sensorless_duty_step_q15 = 0;
        u16 _reserved0 = 0;

        u32 startup_sensorless_comm_period_start_ticks = 0;
        u32 startup_sensorless_comm_period_end_ticks = 0;
        u32 startup_sensorless_comm_period_step_ticks = 0;

        u32 startup_sensorless_bemf_min_period_ticks = 0;
        u16 startup_sensorless_bemf_lock_count = 0;
        u16 _reserved1 = 0;
        u32 startup_sensorless_bemf_timeout_ticks = 0;

        float startup_sensorless_target_volt_v = 0.0f;
        float startup_sensorless_vbus_max_volt_v = 0.0f;

        u32 _reserved2 = 0;
    };

    struct MotorBrakeProfileConfig {
        // Data-driven numeric profile ID selected by brake_profile_id.
        u16 profile_id = 0;
        // kMotorBrakeProfileFlag* bitmask.
        u16 flags = kMotorBrakeProfileFlagEnableDriverBrake;

        // Intent thresholds (Q15).
        u16 brake_drop_th_q15 = 2048;
        u16 brake_release_th_q15 = 1024;
        u16 brake_low_threshold_q15 = 512;
        u16 brake_high_threshold_q15 = 4096;

        // Ramp shaping (Q15 steps per tick).
        u16 brake_ramp_step_q15 = 1365;
        u16 brake_release_ramp_step_q15 = 2730;

        // Optional brake curve multiplier (Q15). 32767 keeps baseline.
        u16 brake_curve_q15 = 32767;
        u16 _reserved0 = 0;
    };

    struct MotorConfig {
        // Defaults enable both shaping and brake intent.
        u32 flags = (kMotorCfgFlagEnableTorqueShape | kMotorCfgFlagEnableBrakeIntent);

        // Torque shaping (raw ADC thresholds, platform-normalized).
        // Publisher should precompute vbus_slope_q15 from (vbus_full_raw - vbus_start_raw).
        u16 vbus_start_raw  = 0;
        u16 vbus_full_raw   = 4095;
        u16 vbus_slope_q15  = 0;    // Precomputed: 32767 / (vbus_full_raw - vbus_start_raw)
        u16 torque_slew_up_ticks = 16;
        u16 torque_slew_down_ticks = 12;
        u16 torque_slew_up_step_q15 = 0;   // Precomputed when ticks > 0 and step is 0.
        u16 torque_slew_down_step_q15 = 0; // Precomputed when ticks > 0 and step is 0.

        // Brake intent thresholds (Q15).
        u16 brake_drop_th_q15          = 2048;
        u16 brake_release_th_q15       = 1024;
        u16 brake_low_threshold_q15    = 512;
        u16 brake_high_threshold_q15   = 4096;

        // Brake ramp. Publisher should precompute brake_ramp_step_q15 from brake_ramp_ticks.
        u16 brake_ramp_ticks           = 24;
        u16 brake_ramp_step_q15        = 0;    // Precomputed: 32767 / brake_ramp_ticks
        u16 brake_release_ramp_ticks   = 12;
        u16 brake_release_ramp_step_q15 = 0;   // Precomputed: 32767 / brake_release_ramp_ticks
        // Q15 LPF alpha for command smoothing in brake intent (0 disables, 32767 passthrough).
        u16 brake_command_lpf_alpha_q15 = 24576;
        u16 _reserved0 = 0;

        // Optional numeric profile selection + table (Engine consumers).
        u16 brake_profile_id = 0;
        u16 brake_profile_count = 0; // Number of valid entries in brake_profiles[].
        MotorBrakeProfileConfig brake_profiles[kMotorBrakeProfileCapacity]{};

        // Motor run gate threshold.
        // If > 0, startup and drive are blocked while vbus_raw < motor_start_vbus_raw.
        u16 motor_start_vbus_raw = 0;
        // If non-zero, poweroff state follows motor_start_vbus_raw gate directly:
        // - vbus < motor_start_vbus_raw  => poweroff active
        // - vbus >= motor_start_vbus_raw => poweroff inactive
        u16 poweroff_follow_motor_start = 0;

        // Power-off brake policy (vbus-based, independent of input).
        // Entry requires:
        // - vbus <= poweroff_brake_enter_vbus_raw, and
        // - either vbus <= poweroff_brake_hard_vbus_raw OR fast drop confirmation.
        u16 poweroff_brake_enter_vbus_raw   = 0;
        u16 poweroff_brake_release_vbus_raw = 0;
        u16 poweroff_brake_hard_vbus_raw    = 0;
        u16 poweroff_brake_drop_min_raw     = 0;
        u16 poweroff_brake_drop_ticks       = 1;
        u16 poweroff_brake_strength_q15     = 0;
        u16 poweroff_brake_itotal_min_raw   = 0;
        u16 poweroff_brake_ramp_ticks       = 0;
        u16 poweroff_brake_ramp_step_q15    = 0;   // Precomputed: 32767 / poweroff_brake_ramp_ticks
        u16 poweroff_brake_enter_ticks      = 2;
        u16 poweroff_brake_release_ticks    = 32;
        u16 poweroff_brake_hold_ticks       = 96;
        u16 _reserved1 = 0;

        // Commutation advance runtime tuning (optional Engine consumers).
        // Units:
        // - comm_adv_q15, comm_adv_max_q15, comm_adv_gain_q15: Q15
        // - comm_adv_min_erpm: Q16.16 electrical RPM threshold
        u16 comm_adv_q15       = 0;
        u16 comm_adv_max_q15   = 0;
        u32 comm_adv_min_erpm  = 0;
        u16 comm_adv_gain_q15  = 0;

        // 12step_zero runtime tuning (optional Engine consumers).
        // Units:
        // - comm_zero_ratio_q15, comm_zero_ramp_q15: Q15
        // - comm_zero_min_erpm: Q16.16 electrical RPM threshold
        // Defaults keep M3.1 baseline: active/zero interleave at 50%.
        u16 comm_zero_ratio_q15 = 16384;
        u32 comm_zero_min_erpm  = 0;
        u16 comm_zero_ramp_q15  = 0;

        // 12step_blend runtime tuning (optional Engine consumers).
        // Units:
        // - comm_blend_q15: Q15 blend strength multiplier
        // - comm_blend_min_erpm: Q16.16 electrical RPM threshold
        // - comm_blend_lut_sel: LUT profile selector
        // Default blend strength keeps M4.2 behavior unchanged.
        u16 comm_blend_q15      = 32767;
        u32 comm_blend_min_erpm = 0;
        u16 comm_blend_lut_sel  = 0;
        u16 _reserved2          = 0;

        MotorObserverConfig observer{};
        MotorStartupSensorlessConfig startup_sensorless{};

        u32 _reserved3 = 0;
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

    static inline u16 compute_ratio_q15(float num, float den) noexcept {
        if (den <= 0.0f) {
            return 0;
        }
        const float r = num / den;
        if (r <= 0.0f) {
            return 0;
        }
        const float q = r * static_cast<float>(kMaxQ15);
        if (q >= static_cast<float>(kMaxQ15)) {
            return kMaxQ15;
        }
        const u16 v = static_cast<u16>(q);
        return (v == 0) ? 1 : v;
    }

    static inline u16 compute_step_q15_from_range(u16 start_q15, u16 end_q15, u16 steps) noexcept {
        if (steps == 0) {
            return 0;
        }
        const u16 s = (end_q15 >= start_q15) ? static_cast<u16>(end_q15 - start_q15)
                                             : static_cast<u16>(start_q15 - end_q15);
        const u16 step = static_cast<u16>(s / steps);
        return (step == 0) ? 1 : step;
    }

    static inline u32 compute_step_u32_from_range(u32 start, u32 end, u16 steps) noexcept {
        if (steps == 0) {
            return 0;
        }
        const u32 s = (end >= start) ? (end - start) : (start - end);
        return (s / steps);
    }

    inline void pipeline_config_publish(const PipelineConfigSnapshot& in_cfg) noexcept {
        PipelineConfigSnapshot cfg = in_cfg;

        // Precompute motor slope if not set.
        if (cfg.motor.vbus_slope_q15 == 0) {
            cfg.motor.vbus_slope_q15 = compute_slope_q15(cfg.motor.vbus_start_raw, cfg.motor.vbus_full_raw);
        }

        // Precompute torque slew steps if requested by ticks.
        if (cfg.motor.torque_slew_up_step_q15 == 0 && cfg.motor.torque_slew_up_ticks > 0) {
            cfg.motor.torque_slew_up_step_q15 = compute_step_q15_from_ticks(cfg.motor.torque_slew_up_ticks);
        }
        if (cfg.motor.torque_slew_down_step_q15 == 0 && cfg.motor.torque_slew_down_ticks > 0) {
            cfg.motor.torque_slew_down_step_q15 = compute_step_q15_from_ticks(cfg.motor.torque_slew_down_ticks);
        }

        // Precompute brake ramp step if not set.
        if (cfg.motor.brake_ramp_step_q15 == 0) {
            cfg.motor.brake_ramp_step_q15 = compute_step_q15_from_ticks(cfg.motor.brake_ramp_ticks);
        }
        if (cfg.motor.brake_release_ramp_step_q15 == 0) {
            cfg.motor.brake_release_ramp_step_q15 = compute_step_q15_from_ticks(cfg.motor.brake_release_ramp_ticks);
        }
        if (cfg.motor.poweroff_brake_ramp_step_q15 == 0) {
            cfg.motor.poweroff_brake_ramp_step_q15 = compute_step_q15_from_ticks(cfg.motor.poweroff_brake_ramp_ticks);
        }

        if (cfg.motor.motor_start_vbus_raw > 0 && cfg.motor.poweroff_brake_hard_vbus_raw == 0) {
            cfg.motor.poweroff_brake_hard_vbus_raw = cfg.motor.motor_start_vbus_raw;
        }
        if (cfg.motor.poweroff_brake_hard_vbus_raw > cfg.motor.poweroff_brake_enter_vbus_raw) {
            cfg.motor.poweroff_brake_enter_vbus_raw = cfg.motor.poweroff_brake_hard_vbus_raw;
        }
        if (cfg.motor.poweroff_brake_release_vbus_raw < cfg.motor.poweroff_brake_enter_vbus_raw) {
            cfg.motor.poweroff_brake_release_vbus_raw = cfg.motor.poweroff_brake_enter_vbus_raw;
        }
        if (cfg.motor.poweroff_brake_hard_vbus_raw == 0
            || cfg.motor.poweroff_brake_hard_vbus_raw > cfg.motor.poweroff_brake_enter_vbus_raw) {
            cfg.motor.poweroff_brake_hard_vbus_raw = cfg.motor.poweroff_brake_enter_vbus_raw;
        }

        if (cfg.motor.brake_profile_count > kMotorBrakeProfileCapacity) {
            cfg.motor.brake_profile_count = kMotorBrakeProfileCapacity;
        }
        for (u16 i = 0; i < cfg.motor.brake_profile_count; ++i) {
            MotorBrakeProfileConfig& p = cfg.motor.brake_profiles[i];
            if (p.brake_ramp_step_q15 == 0) {
                p.brake_ramp_step_q15 = cfg.motor.brake_ramp_step_q15;
            }
            if (p.brake_release_ramp_step_q15 == 0) {
                p.brake_release_ramp_step_q15 = cfg.motor.brake_release_ramp_step_q15;
            }
            if (p.brake_curve_q15 > kMaxQ15) {
                p.brake_curve_q15 = kMaxQ15;
            }
        }

        MotorStartupSensorlessConfig& ss = cfg.motor.startup_sensorless;

        if (ss.startup_sensorless_target_volt_v <= 0.0f) {
            ss.startup_sensorless_target_volt_v = INF_ESC_STARTUP_VOLT_V;
        }

        if (ss.startup_sensorless_align_duty_q15 == 0 &&
            ss.startup_sensorless_vbus_max_volt_v > 0.0f) {
            ss.startup_sensorless_align_duty_q15 =
                compute_ratio_q15(ss.startup_sensorless_target_volt_v, ss.startup_sensorless_vbus_max_volt_v);
        }

        if (ss.startup_sensorless_duty_start_q15 == 0 &&
            ss.startup_sensorless_vbus_max_volt_v > 0.0f) {
            ss.startup_sensorless_duty_start_q15 =
                compute_ratio_q15(ss.startup_sensorless_target_volt_v, ss.startup_sensorless_vbus_max_volt_v);
        }

        if (ss.startup_sensorless_duty_end_q15 == 0 &&
            ss.startup_sensorless_vbus_max_volt_v > 0.0f) {
            ss.startup_sensorless_duty_end_q15 =
                compute_ratio_q15(ss.startup_sensorless_target_volt_v, ss.startup_sensorless_vbus_max_volt_v);
        }

        if (ss.startup_sensorless_duty_step_q15 == 0 && ss.startup_sensorless_ramp_steps > 0) {
            ss.startup_sensorless_duty_step_q15 = compute_step_q15_from_range(
                ss.startup_sensorless_duty_start_q15,
                ss.startup_sensorless_duty_end_q15,
                ss.startup_sensorless_ramp_steps);
        }

        if (ss.startup_sensorless_comm_period_step_ticks == 0 && ss.startup_sensorless_ramp_steps > 0) {
            ss.startup_sensorless_comm_period_step_ticks = compute_step_u32_from_range(
                ss.startup_sensorless_comm_period_start_ticks,
                ss.startup_sensorless_comm_period_end_ticks,
                ss.startup_sensorless_ramp_steps);
        }

        detail::inf_esc_core_motor_pipeline_config_publish(&cfg);
    }

    inline const PipelineConfigSnapshot* pipeline_config_acquire() noexcept {
        return detail::inf_esc_core_motor_pipeline_config_acquire();
    }

} // namespace inf_esc_core::loop::inner::pipeline::api
