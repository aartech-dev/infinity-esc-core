/**
 * @file inner_orchestrator.cpp
 * @brief Top-level inner loop orchestration (Core).
 *
 * This TU collects common raw snapshots and calls selected pipelines.
 * It is a channel coordinator: the actual hot-path work lives behind the
 * external override hooks (control extension, scheme step, sensors).
 *
 * Concurrency: single producer (inner-loop / high-priority context).
 * TU-local statics are mutated only from inf_esc_core_inner_orchestrator_*
 * symbols and are reset by inner_orchestrator_init for fault recovery.
 *
 * [placeholder-version: inner_orchestrator.cpp v8]
 */

#include <inf_esc_core/base/types.hpp>

#include <inf_esc_core/loop/common/adc/input/api_adc_input.hpp>
#include <inf_esc_core/loop/common/safety/api_safety.hpp>
#include <inf_esc_core/loop/common/safety/safety_detectors.hpp>
#include <inf_esc_core/init_registry/api_init_registry.hpp>
#include <inf_esc_core/loop/inner/api/api_inner_orchestrator.hpp>
#include <inf_esc_core/loop/inner/pipeline/adc/api/api_adc_output.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_trace.hpp>
#include <inf_esc_core/loop/outer/watchdog/api_watchdog.hpp>
#include <inf_esc_core/loop/outer/watchdog/api_validation.hpp>

namespace adc_in_api = inf_esc_core::loop::common::adc::input::api;
namespace safety_api = inf_esc_core::loop::common::safety::api;
namespace safety_det_api = inf_esc_core::loop::common::safety;
namespace adc_out_api = inf_esc_core::loop::inner::pipeline::adc::api;
namespace motor_trace_api = inf_esc_core::loop::inner::pipeline::motor::trace::api;
namespace init_registry = inf_esc_core::init_registry;
namespace watchdog_api = inf_esc_core::loop::outer::watchdog::api;
namespace validation_api = inf_esc_core::loop::outer::watchdog::validation::api;

#ifndef INF_ESC_CORE_ENABLE_SAFETY
#define INF_ESC_CORE_ENABLE_SAFETY 1
#endif

#ifndef INF_ESC_CORE_ENABLE_SAFETY_DETECTORS
#define INF_ESC_CORE_ENABLE_SAFETY_DETECTORS 0
#endif

#ifndef INF_ESC_CORE_ENABLE_ADC_OUTPUT_PIPELINE
#define INF_ESC_CORE_ENABLE_ADC_OUTPUT_PIPELINE 0
#endif

#ifndef INF_ESC_CORE_ENABLE_RUNTIME_CONFIG_PUBLISHER
#define INF_ESC_CORE_ENABLE_RUNTIME_CONFIG_PUBLISHER 0
#endif

#ifndef INF_ESC_CORE_ENABLE_MOTOR_TRACE
#define INF_ESC_CORE_ENABLE_MOTOR_TRACE 0
#endif

#ifndef INF_ESC_CORE_ENABLE_OUTER_WATCHDOG
#define INF_ESC_CORE_ENABLE_OUTER_WATCHDOG 0
#endif

#ifndef INF_ESC_CORE_OUTER_WATCHDOG_MAX_EVENTS
#define INF_ESC_CORE_OUTER_WATCHDOG_MAX_EVENTS 16
#endif

namespace {

  using inf_esc_core::base::u8;
  using inf_esc_core::base::u32;

  bool g_initialised = false;
  bool g_runtime_active_set = false;
  u32 g_inner_tick_counter = 0;

#if INF_ESC_CORE_ENABLE_RUNTIME_CONFIG_PUBLISHER
  extern "C" {
    // Generic outer runtime publisher hook (optional, wired by board/feature entry).
    void inf_esc_core_outer_runtime_config_publish_init() noexcept;
    void inf_esc_core_outer_runtime_config_publish_tick() noexcept;
  }
#endif

  extern "C" {
    // Motor pipeline inner tick — implemented by motor pipeline orchestrator TU.
    u8 inf_esc_core_motor_pipeline_tick(
        const adc_in_api::AdcInputSnapshot* adc_sn,
        u8 safety_action) noexcept;

    // Motor pipeline re-init — clears the lazy startup gate so a fresh
    // startup sequence runs on the next tick. Provided by the same TU.
    void inf_esc_core_motor_pipeline_init() noexcept;
  }

} // namespace

extern "C" {

void inf_esc_core_inner_orchestrator_api_rev_1() noexcept {}

void inf_esc_core_inner_orchestrator_init() noexcept {
  validation_api::set_boot_stage(validation_api::BootStage::inner_init);

  // Reset orchestrator-owned state so a re-init produces a clean slate
  // for fault recovery and for host-test reuse.
  g_inner_tick_counter = 0;
  g_runtime_active_set = false;

  adc_in_api::init();

#if INF_ESC_CORE_ENABLE_SAFETY
  safety_api::init();
#endif

#if INF_ESC_CORE_ENABLE_OUTER_WATCHDOG
  watchdog_api::loop::inf_esc_core_watchdog_init();
#endif

#if INF_ESC_CORE_ENABLE_RUNTIME_CONFIG_PUBLISHER
  // Runtime-config publishers may emit UnifiedState extension records on
  // init, so the selected watchdog sink must be ready first.
  inf_esc_core_outer_runtime_config_publish_init();
#endif

#if INF_ESC_CORE_ENABLE_MOTOR_TRACE
  motor_trace_api::loop::inf_esc_core_motor_trace_init();
#endif

#if INF_ESC_CORE_ENABLE_ADC_OUTPUT_PIPELINE
  inf_esc_core_adc_pipeline_init();
#endif

  // Re-arm the motor pipeline lazy startup gate so the next tick starts
  // from a known good state.
  inf_esc_core_motor_pipeline_init();

  // Run the section-based init registry. Every backend TU that needs
  // a cold-start window registers itself via INF_ESC_REGISTER_INIT()
  // (v1, void return) into `inf_esc_init_list`, or via the newer
  // INF_ESC_REGISTER_INIT_V2() (v2, InitStatus return + data ptr +
  // capability binding) into `inf_esc_init_list_v2`. Both iterators
  // run during Phase 2 of the v2.1.0 ABI migration; backends switch
  // from v1 to v2 one TU at a time. Once every backend has migrated,
  // the v1 iterator + section are removed (Phase 6).
  //
  // Phase 2 does NOT yet honour the v2 status counts at the
  // orchestrator gate — failed_count is recorded but no fail-safe
  // is triggered. Phase 3 wires the g_boot_fault flag + inner tick
  // early-return so a non-OK / non-Accepted init enters the safe
  // state with a floating apply_actuation frame.
  init_registry::inf_esc_core_run_init_registry();
  const init_registry::RegistryRunResult v2_result =
      init_registry::inf_esc_core_run_init_registry_v2();
  (void)v2_result;  // Phase 3: consume to set g_boot_fault.

  validation_api::set_boot_stage(validation_api::BootStage::runtime_ready);
  g_initialised = true;
}

void inf_esc_core_inner_orchestrator_tick() noexcept {
  // Safety contract: a tick that runs before init is a no-op. Returning
  // here keeps the hardware in its boot-time safe state (whatever the
  // platform default is) rather than letting an uninitialised pipeline
  // push undefined frames at apply_actuation.
  if (!g_initialised) {
    return;
  }

  // Boot-stage transition runs once on the first tick after init, not
  // on every tick — set_boot_stage writes a watched word and we have no
  // reason to keep stamping the same value over and over at the inner
  // tick rate.
  if (!g_runtime_active_set) {
    validation_api::set_boot_stage(validation_api::BootStage::runtime_active);
    g_runtime_active_set = true;
  }
  ++g_inner_tick_counter;

#if INF_ESC_CORE_ENABLE_RUNTIME_CONFIG_PUBLISHER
  inf_esc_core_outer_runtime_config_publish_tick();
#endif

  // 1) DATA COLLECTION (Raw ADC input is common infra)
  adc_in_api::AdcInputSnapshot adc_sn{};
  adc_in_api::make_snapshot(adc_sn);

#if INF_ESC_CORE_ENABLE_SAFETY && INF_ESC_CORE_ENABLE_SAFETY_DETECTORS
  // 2) SAFETY DETECTORS (publish events into the safety ring before the
  //    action read so the latched state reflects this tick's inputs).
  safety_det_api::detector_vbus_update(adc_sn.vbus_raw, adc_sn.flags, g_inner_tick_counter);
  safety_det_api::detector_hardware_trips(g_inner_tick_counter);
#endif

  // 3) SAFETY PRE-CHECK
  u8 action = 0;
#if INF_ESC_CORE_ENABLE_SAFETY
  action = static_cast<u8>(safety_api::inner_action());
#endif

  // 4) MOTOR PIPELINE
  const u8 applied_action = inf_esc_core_motor_pipeline_tick(&adc_sn, action);

#if INF_ESC_CORE_ENABLE_ADC_OUTPUT_PIPELINE
  // 5) ADC OUTPUT PIPELINE (Core stub or external provider)
  // In Core, control is typically zero (disabled). An external provider
  // may provide real control.
  adc_out_api::AdcControlSnapshot ctrl{};
  adc_out_api::AdcActuationFrame out{};
  inf_esc_core_adc_pipeline_tick(&adc_sn, &ctrl, &out);

  // 6) APPLY ADC OUTPUT
  // Implemented by board/MCU repo or an external platform provider.
  extern "C" void inf_esc_board_apply_adc_actuation(const adc_out_api::AdcActuationFrame* frame) noexcept;
  inf_esc_board_apply_adc_actuation(&out);
#endif

  // 7) SAFETY COMMIT
#if INF_ESC_CORE_ENABLE_SAFETY
  safety_api::inner_commit(static_cast<safety_api::SafetyAction>(applied_action));
#endif

  // The outer-loop watchdog drain (event ring -> sink) is intentionally
  // NOT invoked from the inner tick. It is the host scheduler's
  // responsibility to call inf_esc_core_watchdog_tick() at the slower
  // outer-loop rate; mixing the two would push outer-loop work
  // (event drain, latched-state snapshot, sink dispatch) into every
  // inner tick and break the two-loop separation contract.
}

} // extern "C"
