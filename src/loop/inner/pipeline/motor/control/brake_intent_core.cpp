/*
 * @file brake_intent_core.cpp
 * @brief Brake intent detection with persistent state (re-entrant, multi-instance safe).
 *
 * Logic:
 * - Detect a drop (prev - current > drop_th) OR current < low_threshold -> ramp up brake
 * - Detect release (current > prev + release_th) OR current > high_threshold -> clear brake
 * - Ramp uses precomputed brake_ramp_step_q15 (no division in inner loop)
 *
 * [placeholder-version: brake_intent_core.cpp v5]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_pipeline_snapshots.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

namespace {
    using inf_esc_core::base::u16;
    using inf_esc_core::base::u32;

    static constexpr u16 kMaxQ15 = 32767;

    static inline u16 clamp_q15(u32 v) noexcept {
        return (v > static_cast<u32>(kMaxQ15)) ? kMaxQ15 : static_cast<u16>(v);
    }
} // namespace

extern "C" {

void inf_esc_core_motor_brake_intent_update(
    const inf_esc_core::loop::inner::pipeline::motor::api::PipelineConfigSnapshot* cfg,
    inf_esc_core::loop::inner::pipeline::motor::api::PipelinePersistentState* rt,
    inf_esc_core::loop::inner::pipeline::motor::api::PipelineStateSnapshot* state) noexcept {

    if (!rt || !state) {
        return;
    }

    const motor_api::PipelineConfigSnapshot default_cfg{};
    const motor_api::PipelineConfigSnapshot* c = cfg ? cfg : &default_cfg;

    const u32 flags = c->motor.flags;
    const bool enabled = (flags & motor_api::kCfgFlagEnableBrakeIntent) != 0u;

    if (!enabled) {
        rt->brake_ramp_state_q15 = 0;
        rt->brake_prev_command_q15 = state->input.command_q15;
        state->brake_strength_q15 = 0;
        return;
    }

    const u16 current = state->input.command_q15;
    const u16 prev = rt->brake_prev_command_q15;

    const u16 drop_th = c->motor.brake_drop_th_q15;
    const u16 release_th = c->motor.brake_release_th_q15;

    const u16 low_th = c->motor.brake_low_threshold_q15;
    const u16 high_th = c->motor.brake_high_threshold_q15;

    const u16 ramp_step = c->motor.brake_ramp_step_q15;

    const bool drop_detected = (prev > current) && (static_cast<u16>(prev - current) > drop_th);
    const bool release_detected = (current > static_cast<u16>(prev + release_th));

    if (drop_detected || (current < low_th)) {
        const u32 next = static_cast<u32>(rt->brake_ramp_state_q15) + static_cast<u32>(ramp_step);
        rt->brake_ramp_state_q15 = clamp_q15(next);
    }

    if (release_detected || (current > high_th)) {
        rt->brake_ramp_state_q15 = 0;
    }

    rt->brake_prev_command_q15 = current;
    state->brake_strength_q15 = rt->brake_ramp_state_q15;
}

} // extern "C"
