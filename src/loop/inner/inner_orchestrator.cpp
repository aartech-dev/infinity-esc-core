/*
 * @file inner_orchestrator.cpp
 * @brief Top-level inner loop orchestration (Core).
 *
 * This TU collects common raw snapshots and calls selected pipelines.
 *
 * [placeholder-version: inner_orchestrator.cpp v1]
 */

#include <inf_esc_core/base/types.hpp>

#include <inf_esc_core/loop/common/adc/input/api_adc_input.hpp>
#include <inf_esc_core/loop/inner/pipeline/adc/api/api_adc_output.hpp>

namespace adc_in_api = inf_esc_core::loop::common::adc::input::api;
namespace adc_out_api = inf_esc_core::loop::inner::pipeline::adc::api;

#ifndef INF_ESC_ENABLE_SAFETY
#define INF_ESC_ENABLE_SAFETY 1
#endif

#ifndef INF_ESC_ENABLE_ADC_OUTPUT_PIPELINE
#define INF_ESC_ENABLE_ADC_OUTPUT_PIPELINE 0
#endif

namespace {

  using inf_esc_core::base::u8;

#if INF_ESC_ENABLE_SAFETY
  extern "C" {
    // Minimal inner safety ABI (to be implemented by safety module).
    // action values are intentionally opaque here (0=ok, 1=derate, 2=cutoff suggested).
    u8 inf_esc_core_safety_inner_action() noexcept;
    void inf_esc_core_safety_inner_commit(u8 action) noexcept;
  }
#endif

  extern "C" {
    // Motor pipeline inner tick.
    // Implemented by motor pipeline orchestrator TU.
    void inf_esc_core_motor_pipeline_tick(
        const adc_in_api::AdcInputSnapshot* adc_sn
#if INF_ESC_ENABLE_SAFETY
        ,
        u8 safety_action
#endif
    ) noexcept;
  }

} // namespace

extern "C" {

void inf_esc_core_inner_orchestrator_init() noexcept {
  adc_in_api::init();

#if INF_ESC_ENABLE_ADC_OUTPUT_PIPELINE
  inf_esc_core_adc_pipeline_init();
#endif
}

void inf_esc_core_inner_orchestrator_tick() noexcept {
  // 1) DATA COLLECTION (Raw ADC input is common infra)
  adc_in_api::AdcInputSnapshot adc_sn{};
  adc_in_api::make_snapshot(adc_sn);

#if INF_ESC_ENABLE_SAFETY
  // 2) SAFETY PRE-CHECK
  const u8 action = inf_esc_core_safety_inner_action();
#endif

  // 3) MOTOR PIPELINE
  inf_esc_core_motor_pipeline_tick(
      &adc_sn
#if INF_ESC_ENABLE_SAFETY
      ,
      action
#endif
  );

#if INF_ESC_ENABLE_ADC_OUTPUT_PIPELINE
  // 4) ADC OUTPUT PIPELINE (Core stub or Engine)
  // In Core, control is typically zero (disabled). Engine may provide real control.
  adc_out_api::AdcControlSnapshot ctrl{};
  adc_out_api::AdcActuationFrame out{};
  inf_esc_core_adc_pipeline_tick(&adc_sn, &ctrl, &out);

  // 5) APPLY ADC OUTPUT
  // Implemented by board/MCU repo or Engine platform layer.
  extern "C" void inf_esc_board_apply_adc_actuation(const adc_out_api::AdcActuationFrame* frame) noexcept;
  inf_esc_board_apply_adc_actuation(&out);
#endif

#if INF_ESC_ENABLE_SAFETY
  // 6) SAFETY COMMIT
  inf_esc_core_safety_inner_commit(action);
#endif
}

} // extern "C"
