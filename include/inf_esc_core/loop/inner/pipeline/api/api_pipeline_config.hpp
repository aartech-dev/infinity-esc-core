#pragma once
/**
 * @file api_pipeline_config.hpp
 * @brief Shared pipeline config snapshot (rulebook) for all Inner pipelines.
 *
 * Single, shared config "rulebook" published by Outer and acquired by
 * Inner at tick start. Individual pipelines (motor, adc, etc.) read-only
 * their own section.
 *
 * Concurrency:
 *  - Single producer (Outer) publishes via pipeline_config_publish().
 *    Publisher must serialize its own publish() calls.
 *  - Single or multiple consumers (Inner pipelines) acquire via
 *    pipeline_config_acquire() once per tick and treat the returned
 *    pointer as read-only for the rest of the tick.
 *  - Backed by a double-buffered atomic pointer (release/acquire), see
 *    pipeline_config_manager.cpp.
 *
 * Hot path: acquire() runs once per inner-loop tick. publish() runs at
 * the much slower Outer rate, so it carries the expensive derived-value
 * precomputation below; Inner consumes pre-baked values with O(1) math.
 *
 * Design goals:
 *  - POD-like structs, no dynamic allocation, no standard library.
 *  - Expensive derivations are precomputed on the publisher side (Outer).
 *  - Inner consumes precomputed values with constant-time math.
 *  - External-provider control features stay opaque to Core and are
 *    carried only as fixed-size extension storage.
 *
 * Wire layout is locked by the static_asserts at the bottom of each
 * struct definition.
 *
 * [placeholder-version: api_pipeline_config.hpp v12]
 */

#include <inf_esc_core/base/types.hpp>

#ifndef INF_ESC_STARTUP_VOLT_V
#define INF_ESC_STARTUP_VOLT_V 1.8f
#endif

namespace inf_esc_core::loop::inner::pipeline::api {

    using base::u16;
    using base::u32;

    // Core-owned motor feature flags (PipelineConfigSnapshot::motor.flags).
    static constexpr u32 kMotorCfgFlagEnableObserverConfig = (1u << 0);

    // External-provider control payload storage capacities.
    static constexpr u16 kMotorControlConfigWordCapacity = 48;
    static constexpr u16 kMotorControlStateWordCapacity = 24;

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

    static_assert(sizeof(MotorObserverConfig) == 52,
        "MotorObserverConfig ABI size must be 52 bytes; bump rev symbol on intentional change");
    static_assert(alignof(MotorObserverConfig) == 4,
        "MotorObserverConfig must be 4-byte aligned to match wire layout");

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

    static_assert(sizeof(MotorStartupSensorlessConfig) == 56,
        "MotorStartupSensorlessConfig ABI size must be 56 bytes; bump rev symbol on intentional change");
    static_assert(alignof(MotorStartupSensorlessConfig) == 4,
        "MotorStartupSensorlessConfig must be 4-byte aligned to match wire layout");

    struct MotorConfig {
        u32 flags = 0;

        // Opaque external-provider control payload. Core treats this as a fixed-size blob.
        u16 control_extension_schema = 0;
        u16 _reserved0 = 0;
        u32 control_extension_words[kMotorControlConfigWordCapacity]{};

        // Optional commutation runtime tuning (external consumers).
        // Units:
        // - comm_adv_q15, comm_adv_max_q15, comm_adv_gain_q15: Q15
        // - comm_adv_min_erpm: Q16.16 electrical RPM threshold
        u16 comm_adv_q15       = 0;
        u16 comm_adv_max_q15   = 0;
        u32 comm_adv_min_erpm  = 0;
        u16 comm_adv_gain_q15  = 0;

        // Zero-dwell commutation tuning (optional external consumers).
        // Units:
        // - comm_zero_ratio_q15, comm_zero_ramp_q15: Q15
        // - comm_zero_min_erpm: Q16.16 electrical RPM threshold
        u16 comm_zero_ratio_q15 = 16384;
        u32 comm_zero_min_erpm  = 0;
        u16 comm_zero_ramp_q15  = 0;

        // Commutation blend / higher-rate runtime tuning (optional external
        // consumers).
        // Units:
        // - comm_blend_q15: Q15 blend strength multiplier
        // - comm_blend_min_erpm: Q16.16 electrical RPM threshold
        // - comm_blend_lut_sel: LUT profile selector
        u16 comm_blend_q15      = 32767;
        u32 comm_blend_min_erpm = 0;
        u16 comm_blend_lut_sel  = 0;
        u16 _reserved1          = 0;

        MotorObserverConfig observer{};
        MotorStartupSensorlessConfig startup_sensorless{};

        u32 _reserved2 = 0;
    };

    static_assert(sizeof(MotorConfig) == 340,
        "MotorConfig ABI size must be 340 bytes; bump rev symbol on intentional change");
    static_assert(alignof(MotorConfig) == 4,
        "MotorConfig must be 4-byte aligned to match wire layout");

    struct AdcConfig {
        // Reserved for ADC pipeline rulebook section (external providers may extend).
        u32 flags = 0;
        u16 _reserved0 = 0;
        u16 _reserved1 = 0;
        u16 _reserved2 = 0;
        u16 _reserved3 = 0;
    };

    static_assert(sizeof(AdcConfig) == 12,
        "AdcConfig ABI size must be 12 bytes; bump rev symbol on intentional change");
    static_assert(alignof(AdcConfig) == 4,
        "AdcConfig must be 4-byte aligned to match wire layout");

    struct PipelineConfigSnapshot {
        // Common flags for global pipeline behaviour (reserved).
        u32 flags = 0;

        MotorConfig motor{};
        AdcConfig   adc{};

        u32 _reserved0 = 0;
    };

    static_assert(sizeof(PipelineConfigSnapshot) == 360,
        "PipelineConfigSnapshot ABI size must be 360 bytes; bump rev symbol on intentional change");
    static_assert(alignof(PipelineConfigSnapshot) == 4,
        "PipelineConfigSnapshot must be 4-byte aligned to match wire layout");

    namespace detail {
        extern "C" {

        // Producer publishes a new config view (release-store inside).
        // The published payload is shared by every Inner pipeline; the
        // symbol name reflects the inner-loop scope, not motor-specifics.
        void inf_esc_core_inner_pipeline_config_publish(const PipelineConfigSnapshot* cfg) noexcept;

        // Consumer acquires the active config pointer for the duration of
        // the tick (acquire-load inside). Treat the returned pointer as
        // read-only and do not retain it across tick boundaries.
        const PipelineConfigSnapshot* inf_esc_core_inner_pipeline_config_acquire() noexcept;

        } // extern "C"
    } // namespace detail

    static constexpr u16 kMaxQ15 = 32767;

    static inline u16 clamp_q15_u16(u32 v) noexcept {
        return (v > static_cast<u32>(kMaxQ15)) ? kMaxQ15 : static_cast<u16>(v);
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

        detail::inf_esc_core_inner_pipeline_config_publish(&cfg);
    }

    inline const PipelineConfigSnapshot* pipeline_config_acquire() noexcept {
        return detail::inf_esc_core_inner_pipeline_config_acquire();
    }

} // namespace inf_esc_core::loop::inner::pipeline::api
