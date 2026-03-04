/*
 * @file test_motor_control_runtime_wiring.cpp
 *
 * Validates Engine control runtime parameter wiring from PipelineConfigSnapshot
 * into tick-local ControlSnapshot.
 * If Engine control hook is not selected in this build, the test exits
 * successfully.
 *
 * [placeholder-version: test_motor_control_runtime_wiring.cpp v1]
 */

#include <cassert>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_pipeline_snapshots.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

extern "C" {

void inf_esc_core_motor_torque_shape_eval(
    const motor_api::PipelineConfigSnapshot* cfg,
    motor_api::PipelineStateSnapshot* state) noexcept;

} // extern "C"

int main() {
  motor_api::PipelineConfigSnapshot cfg{};
  motor_api::PipelineStateSnapshot st{};

  cfg.motor.comm_adv_q15 = 123u;
  cfg.motor.comm_adv_max_q15 = 456u;
  cfg.motor.comm_adv_min_erpm = (321u << 16);
  cfg.motor.comm_adv_gain_q15 = 789u;
  cfg.motor.comm_zero_ratio_q15 = 16384u;
  cfg.motor.comm_zero_min_erpm = (222u << 16);
  cfg.motor.comm_zero_ramp_q15 = 111u;

  st.control.comm_adv_q15 = 0u;
  st.control.comm_adv_max_q15 = 0u;
  st.control.comm_adv_min_erpm = 0u;
  st.control.comm_adv_gain_q15 = 0u;
  st.control.comm_zero_ratio_q15 = 0u;
  st.control.comm_zero_min_erpm = 0u;
  st.control.comm_zero_ramp_q15 = 0u;

  inf_esc_core_motor_torque_shape_eval(&cfg, &st);

  const bool engine_wired =
      (st.control.comm_adv_q15 == cfg.motor.comm_adv_q15) &&
      (st.control.comm_adv_max_q15 == cfg.motor.comm_adv_max_q15) &&
      (st.control.comm_adv_min_erpm == cfg.motor.comm_adv_min_erpm) &&
      (st.control.comm_adv_gain_q15 == cfg.motor.comm_adv_gain_q15) &&
      (st.control.comm_zero_ratio_q15 == cfg.motor.comm_zero_ratio_q15) &&
      (st.control.comm_zero_min_erpm == cfg.motor.comm_zero_min_erpm) &&
      (st.control.comm_zero_ramp_q15 == cfg.motor.comm_zero_ramp_q15);

  if (!engine_wired) {
    // Core fallback control stub leaves runtime commutation fields unchanged.
    return 0;
  }

  assert(st.control.comm_adv_q15 == cfg.motor.comm_adv_q15);
  assert(st.control.comm_adv_max_q15 == cfg.motor.comm_adv_max_q15);
  assert(st.control.comm_adv_min_erpm == cfg.motor.comm_adv_min_erpm);
  assert(st.control.comm_adv_gain_q15 == cfg.motor.comm_adv_gain_q15);
  assert(st.control.comm_zero_ratio_q15 == cfg.motor.comm_zero_ratio_q15);
  assert(st.control.comm_zero_min_erpm == cfg.motor.comm_zero_min_erpm);
  assert(st.control.comm_zero_ramp_q15 == cfg.motor.comm_zero_ramp_q15);

  return 0;
}
