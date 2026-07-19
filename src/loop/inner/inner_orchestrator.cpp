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
#include <inf_esc_core/diag/api_diag_codes.hpp>
#include <inf_esc_core/diag/api_diag_event.hpp>
#include <inf_esc_core/loop/inner/api/api_inner_orchestrator.hpp>
#include <inf_esc_core/loop/inner/pipeline/adc/api/api_adc_output.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_actuation.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_apply_actuation.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/api/api_trace.hpp>
#include <inf_esc_core/loop/outer/watchdog/api_watchdog.hpp>
#include <inf_esc_core/loop/outer/watchdog/api_validation.hpp>

namespace adc_in_api = inf_esc_core::loop::common::adc::input::api;
namespace safety_api = inf_esc_core::loop::common::safety::api;
namespace safety_det_api = inf_esc_core::loop::common::safety;
namespace adc_out_api = inf_esc_core::loop::inner::pipeline::adc::api;
namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;
namespace inner_api = inf_esc_core::loop::inner::api;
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
  bool g_boot_fault = false;       ///< set by Phase 3 gate when any v2 init returned non-OK
  u32 g_inner_tick_counter = 0;
  bool g_first_pipeline_tick_captured = false;  // Task #18 — bootstrap phase 6

#if INF_ESC_CORE_ENABLE_RUNTIME_CONFIG_PUBLISHER
  extern "C" {
    // Per-tick runtime-config publisher hook (init moved to init_list_v2).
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

    // Engine bootstrap phase snapshot. Strong override lives in
    // esc.engine/src/bootstrap/bootstrap_engine.cpp when Engine is in
    // the link graph (Performance, Standard with Engine boards);
    // Core-only Public Remora uses the weak no-op default below.
    void inf_esc_engine_bootstrap_phase_snapshot(u8 phase_id) noexcept;
  }

} // namespace

extern "C" __attribute__((weak))
void inf_esc_engine_bootstrap_phase_snapshot(u8 /*phase_id*/) noexcept {}


extern "C" {

void inf_esc_core_inner_orchestrator_api_rev_1() noexcept {}

void inf_esc_core_inner_orchestrator_init() noexcept {
  validation_api::set_boot_stage(validation_api::BootStage::inner_init);

  // Reset orchestrator-owned state so a re-init produces a clean slate
  // for fault recovery and for host-test reuse.
  g_inner_tick_counter = 0;
  g_runtime_active_set = false;
  g_first_pipeline_tick_captured = false;

  // v2.1.0 Phase 3.B-tail: every legacy init that used to be called
  // explicitly here is now an INF_ESC_REGISTER_INIT_V2 entry in its
  // own TU (adc_in_api::init, safety_api::init, motor_pipeline_init,
  // watchdog_init, runtime_config_publish_init, motor_trace_init,
  // adc_pipeline_init). The init_list_v2 iterator below runs every
  // registered entry in section order. No more #if-gated calls in
  // the orchestrator — build-time selection happens at the cmake
  // source-list level, exactly like the rest of the registry.

  // Run the section-based init registry. Every subsystem TU that
  // needs a cold-start window registers itself via
  // INF_ESC_REGISTER_INIT_V2 (v2, InitStatus return + data ptr +
  // capability binding) into `inf_esc_init_list_v2`. The v1
  // iterator keeps running for legacy entries that haven't migrated
  // yet (Phase 6 removes it).
  //
  init_registry::inf_esc_core_run_init_registry();
  init_registry::RegistryRunResult v2_result =
      init_registry::inf_esc_core_run_init_registry_v2();

  // Engine feature_list boot init. `inf_esc_engine_run_features_init`
  // has a WEAK DEFAULT in this file (just below) that returns an empty
  // result; Engine builds ship a STRONG override in
  // `esc.engine/src/feature_registry/feature_registry.cpp` that walks
  // the engine_feature_list section. When Engine is linked the strong
  // definition wins, ld extracts feature_registry.cpp.o from the static
  // archive, and the boot iterator runs every registered feature's
  // init_fn. Core-only Public Remora builds keep the weak default and
  // the call is a no-op.
  //
  // The unconditional call (no weak-pointer check) is intentional: it
  // is the strong reference that triggers archive extraction when
  // Engine is in scope. A weak-pointer null check would prevent the
  // archive pull and the strong def would never be loaded.
  extern init_registry::RegistryRunResult
      inf_esc_engine_run_features_init() noexcept;
  const init_registry::RegistryRunResult features_result =
      inf_esc_engine_run_features_init();
  v2_result.total_entries   += features_result.total_entries;
  v2_result.ok_count        += features_result.ok_count;
  v2_result.accepted_count  += features_result.accepted_count;
  v2_result.failed_count    += features_result.failed_count;
  if (features_result.failed_count > 0u &&
      v2_result.first_failure == init_registry::InitStatus::kOk) {
      v2_result.first_failure       = features_result.first_failure;
      v2_result.first_failure_index = features_result.first_failure_index;
  }

  // Phase 3 gate: drone-safety contract. If any v2 init returned
  // non-OK / non-Accepted, the boot-fault flag stays set and the
  // tick refuses to drive the motor. The tick itself still runs (so
  // the outer-loop watchdog stays petted), but instead of driving
  // the pipeline it pushes one floating ActuationFrame and returns.
  // A broken board needs human intervention; the firmware does not
  // pretend everything is fine when init reported failure.
  g_boot_fault = (v2_result.failed_count > 0u);

  // Name the init failure in the firmware diagnostic log. This is a
  // firmware-domain event (init-registry band); it flows through the EVENT
  // lane to the watchdog and the persistent firmware store. Catastrophic
  // failures that never reach the outer loop are still covered separately by
  // the bootloader-owned boot store.
  if (g_boot_fault) {
    inf_esc_core::base::u16 code = inf_esc_core::diag::kDiagInitEntryHardwareFault;
    switch (v2_result.first_failure) {
      case init_registry::InitStatus::kAbiMismatch:
        code = inf_esc_core::diag::kDiagInitEntryAbiMismatch; break;
      case init_registry::InitStatus::kBoardMisconfigured:
        code = inf_esc_core::diag::kDiagInitEntryMisconfigured; break;
      default:
        code = inf_esc_core::diag::kDiagInitEntryHardwareFault; break;
    }
    inf_esc_core_diag_emit(code, inf_esc_core::diag::kDiagSevFatal,
                           v2_result.first_failure_index);
  }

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

  // Phase 3 boot-fault gate: when init reported failure we KEEP TICKING
  // (so the outer-loop watchdog stays petted — registry hang must not
  // stall the inner loop, drone-safety contract from
  // api_init_registry.hpp) but refuse to drive the motor. One floating
  // ActuationFrame goes out per tick so any HW that did initialise gets
  // a defined safe command, then we return without touching the motor
  // pipeline. Re-running orchestrator_init() clears the flag if every
  // v2 init returns kOk on the next attempt.
  if (g_boot_fault) {
    motor_api::ActuationFrame safe_frame{};
    safe_frame.mode = motor_api::ActuationMode::floating;
    safe_frame.duty_q15 = 0u;
    inner_api::apply_actuation(&safe_frame);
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
  safety_det_api::detector_host_link(g_inner_tick_counter);
#endif

  // 3) SAFETY PRE-CHECK
  u8 action = 0;
#if INF_ESC_CORE_ENABLE_SAFETY
  action = static_cast<u8>(safety_api::inner_action());
#endif

  // 4) MOTOR PIPELINE
  const u8 applied_action = inf_esc_core_motor_pipeline_tick(&adc_sn, action);
  (void)applied_action;  // consumed by INF_ESC_CORE_ENABLE_SAFETY branch below

  // Task #18: first_pipeline_tick boundary. Sampled the first time
  // motor_pipeline_tick returns from a non-boot-fault tick (the
  // boot-fault path early-returned above; we only reach here after a
  // real pipeline run). Subsequent ticks short-circuit on the flag.
  // The Engine bootstrap TU provides the strong symbol on Engine
  // builds; Core-only Public Remora uses the weak no-op default
  // declared at the bottom of this file.
  if (!g_first_pipeline_tick_captured) {
    inf_esc_engine_bootstrap_phase_snapshot(6u);  // first_pipeline_tick
    g_first_pipeline_tick_captured = true;
  }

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

bool inf_esc_core_inner_orchestrator_boot_ok() noexcept {
  return g_initialised && !g_boot_fault;
}

} // extern "C"
