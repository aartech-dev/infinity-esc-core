/*
 * @file brake_intent_core.cpp
 * @brief Core brake intent: drop-trigger + ramp in ticks.
 *
 * Detects rapid command drops (intent) and ramps braking strength deterministically.
 * Produces brake_strength_q15 in range [0..32767].
 *
 * [placeholder-version: brake_intent_core.cpp v3]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_pipeline_snapshots.hpp>

namespace {
  using inf_esc_core::base::u16;

  static u16 g_prev_command = 0;
  static u16 g_brake_ramp_state = 0;

#ifndef INF_ESC_CORE_BRAKE_DROP_ON_Q15
#define INF_ESC_CORE_BRAKE_DROP_ON_Q15 2048
#endif

#ifndef INF_ESC_CORE_BRAKE_RELEASE_Q15
#define INF_ESC_CORE_BRAKE_RELEASE_Q15 1024
#endif

#ifndef INF_ESC_CORE_BRAKE_RAMP_TICKS
#define INF_ESC_CORE_BRAKE_RAMP_TICKS 24
#endif

  static constexpr u16 kMaxQ15 = 32767;

  static inline u16 step_q15_from_ticks(u16 ramp_ticks) noexcept {
    const u16 ticks = (ramp_ticks == 0) ? 1 : ramp_ticks;
    u16 s = static_cast<u16>(kMaxQ15 / ticks);
    if (s == 0) s = 1;
    return s;
  }

  static inline u16 step_q15_legacy() noexcept {
    const u16 ticks = (INF_ESC_CORE_BRAKE_RAMP_TICKS == 0) ? 1 : static_cast<u16>(INF_ESC_CORE_BRAKE_RAMP_TICKS);
    u16 s = static_cast<u16>(kMaxQ15 / ticks);
    if (s == 0) s = 1;
    return s;
  }

  static inline u16 clamp_q15(u16 v) noexcept {
    return (v > kMaxQ15) ? kMaxQ15 : v;
  }
}

extern "C" {

// Legacy ABI entrypoint kept intact to avoid breaking existing motor_pipeline.cpp.
void inf_esc_core_motor_brake_intent_update(u16 current_q15, u16* strength_out) noexcept {
  if (!strength_out) {
    g_prev_command = current_q15;
    return;
  }

  const bool drop_detected =
      (g_prev_command > current_q15) &&
      static_cast<u16>(g_prev_command - current_q15) > static_cast<u16>(INF_ESC_CORE_BRAKE_DROP_ON_Q15);

  const bool release_detected =
      (current_q15 > static_cast<u16>(g_prev_command + static_cast<u16>(INF_ESC_CORE_BRAKE_RELEASE_Q15)));

  const u16 step = step_q15_legacy();

  if (drop_detected || (current_q15 < 512u)) {
    if (g_brake_ramp_state < static_cast<u16>(kMaxQ15 - step)) {
      g_brake_ramp_state = static_cast<u16>(g_brake_ramp_state + step);
    } else {
      g_brake_ramp_state = kMaxQ15;
    }
  }

  if (release_detected || (current_q15 > 4096u)) {
    g_brake_ramp_state = 0;
  }

  g_prev_command = current_q15;
  *strength_out = clamp_q15(g_brake_ramp_state);
}

// Snapshot ABI entrypoint (new): reads cfg, writes state.
// This is NOT used unless motor_pipeline.cpp is updated to call it.
void inf_esc_core_motor_brake_intent_update_snap(
    const inf_esc_core::loop::inner::pipeline::motor::api::PipelineConfigSnapshot* cfg,
    inf_esc_core::loop::inner::pipeline::motor::api::PipelineStateSnapshot* state) noexcept {

  using motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

  if (!state) {
    return;
  }

  const motor_api::PipelineConfigSnapshot default_cfg{};
  const motor_api::PipelineConfigSnapshot* c = cfg ? cfg : &default_cfg;

  const bool enabled = (c->flags & motor_api::kCfgFlagEnableBrakeIntent) != 0u;
  if (!enabled) {
    state->brake_strength_q15 = 0;
    g_prev_command = state->input.command_q15;
    g_brake_ramp_state = 0;
    return;
  }

  const u16 current_q15 = state->input.command_q15;

  const u16 drop_th = c->brake_drop_threshold_q15;
  const u16 rel_th  = c->brake_release_threshold_q15;
  const u16 step    = step_q15_from_ticks(c->brake_ramp_ticks);

  const bool drop_detected =
      (g_prev_command > current_q15) &&
      static_cast<u16>(g_prev_command - current_q15) > drop_th;

  const bool release_detected =
      (current_q15 > static_cast<u16>(g_prev_command + rel_th));

  if (drop_detected || (current_q15 < 512u)) {
    if (g_brake_ramp_state < static_cast<u16>(kMaxQ15 - step)) {
      g_brake_ramp_state = static_cast<u16>(g_brake_ramp_state + step);
    } else {
      g_brake_ramp_state = kMaxQ15;
    }
  }

  if (release_detected || (current_q15 > 4096u)) {
    g_brake_ramp_state = 0;
  }

  g_prev_command = current_q15;
  state->brake_strength_q15 = clamp_q15(g_brake_ramp_state);
}

} // extern "C"
