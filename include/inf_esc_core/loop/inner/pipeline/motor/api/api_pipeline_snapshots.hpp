#pragma once
/**
 * @file api_pipeline_snapshots.hpp
 * @brief Motor pipeline snapshots: shared Config (rulebook), tick-local
 *        State (journal), and Persistent (history).
 *
 * Rules:
 *  - PipelineConfigSnapshot is the shared rulebook for all Inner
 *    pipelines. It is published by Outer and acquired by Inner.
 *  - PipelineStateSnapshot is tick-local only. It must not escape the
 *    inner loop or be stored.
 *  - PipelinePersistentState lives across ticks and is owned by the motor
 *    pipeline instance.
 *
 * Hot path: PipelineStateSnapshot is constructed on the inner-loop tick
 * path and read by every downstream pipeline stage within the same tick.
 * The exact tick rate is board-defined; Core makes no assumption about
 * it. The wire layout below is an ABI hot spot — keep the static_asserts
 * in lock-step with any field changes.
 *
 * Concurrency:
 *  - PipelineStateSnapshot: single-producer (the inner loop), no sharing.
 *  - PipelineConfigSnapshot: published by Outer with a release store and
 *    acquired by Inner with an acquire load; the publish/acquire wrappers
 *    below forward to the pipeline_config infrastructure that owns the
 *    actual atomic ordering.
 *  - PipelinePersistentState: owned by the pipeline instance; mutated and
 *    read on the same producer.
 *
 * This header is POD-like and avoids the standard library.
 *
 * [placeholder-version: api_pipeline_snapshots.hpp v9]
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

    // Re-export Core-owned motor feature flags.
    static constexpr u32 kCfgFlagEnableObserverConfig =
        inf_esc_core::loop::inner::pipeline::api::kMotorCfgFlagEnableObserverConfig;

    static constexpr u16 kControlStateWordCapacity =
        inf_esc_core::loop::inner::pipeline::api::kMotorControlStateWordCapacity;

    struct PipelinePersistentState {
        u32 control_extension_schema = 0;
        u32 control_extension_words[kControlStateWordCapacity]{};
    };

    static_assert(alignof(PipelinePersistentState) == 4,
        "PipelinePersistentState must be 4-byte aligned (u32 word array);"
        " bump rev symbol on intentional change");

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
        u8 _reserved1 = 0;  // Pad to align startup_sensorless_flags on 4 bytes.
        u32 startup_sensorless_flags = 0;

        // Composite-state flag bitmask. Bits 0..31 are reserved for future
        // canonical signalling (e.g. inter-stage hints); producers MUST
        // leave 0 until a higher revision symbol assigns them.
        u32 flags = 0;
    };

    static_assert(sizeof(PipelineStateSnapshot) == 72,
        "PipelineStateSnapshot ABI size must be 72 bytes; bump rev symbol on intentional change");
    static_assert(alignof(PipelineStateSnapshot) == 4,
        "PipelineStateSnapshot must be 4-byte aligned to match wire layout");

    // PipelineConfigSnapshot publish/acquire: thin pass-through to the
    // pipeline_config infrastructure. Publish is release-store; acquire is
    // acquire-load. Both are wait-free; safe to call from the inner loop.
    inline void pipeline_config_publish(const PipelineConfigSnapshot& cfg) noexcept {
        inf_esc_core::loop::inner::pipeline::api::pipeline_config_publish(cfg);
    }

    inline const PipelineConfigSnapshot* pipeline_config_acquire() noexcept {
        return inf_esc_core::loop::inner::pipeline::api::pipeline_config_acquire();
    }

} // namespace inf_esc_core::loop::inner::pipeline::motor::api
