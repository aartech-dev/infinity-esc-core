/**
 * @file startup_stub.cpp
 * @brief Bare baseline TU for the sensorless startup module (Core).
 *
 * Selected by CMake when the sensorless startup feature is disabled (or
 * when an external override deliberately routes here). Provides the
 * unified motor startup C symbols defined in api_startup_sensorless.hpp
 * by emitting a floating actuation frame and an idle/inactive status.
 *
 * Hot-path role: this is NOT a no-op test fixture. When linked it runs on
 * the inner-loop tick path the same as the sensorless implementation; the
 * branchless writes and the value-initialised aggregates are intentional
 * and trivially folded by the compiler. Treat changes here with the same
 * scrutiny as startup_sensorless.cpp.
 *
 * Concurrency: stateless. Safe to call from the inner-loop producer.
 *
 * [placeholder-version: startup_stub.cpp v2]
 */

#include <inf_esc_core/init_registry/api_init_registry.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/startup/sensorless/api/api_startup_sensorless.hpp>

namespace startup_api = inf_esc_core::loop::inner::pipeline::motor::startup::sensorless::api;

extern "C" {

void inf_esc_core_motor_startup_sensorless_api_rev_1() noexcept {}

void inf_esc_core_motor_startup_sensorless_init() noexcept {}

void inf_esc_core_motor_startup_sensorless_tick(
    const startup_api::MotorStartupSensorlessConfig* /*cfg*/,
    const startup_api::InputSnapshot* /*in*/,
    const startup_api::SensorsSnapshot* /*s*/,
    const startup_api::ControlSnapshot* /*c*/,
    const startup_api::AdcInputSnapshot* /*adc*/,
    startup_api::ActuationFrame* out_frame,
    startup_api::StartupSensorlessStatus* out_status) noexcept {
  if (out_frame) {
    // Default-constructed ActuationFrame: floating, all phases floating,
    // duty_q15 = 0. Single memset on Cortex-M.
    *out_frame = startup_api::ActuationFrame{};
  }
  if (out_status) {
    // Value-init zeroes every field including state=idle, the active /
    // handoff_ready / flags counters, and any future additions. The
    // explicit assignments that earlier versions duplicated have been
    // dropped to avoid drift if the struct grows.
    *out_status = startup_api::StartupSensorlessStatus{};
  }
}

} // extern "C"

namespace {
::inf_esc_core::init_registry::InitStatus motor_startup_sensorless_init_v2() noexcept {
    inf_esc_core_motor_startup_sensorless_init();
    return ::inf_esc_core::init_registry::InitStatus::kOk;
}
}  // namespace

// Stub variant — atom 0 = no capability binding.
INF_ESC_REGISTER_INIT_V2_PRIO(
    motor_startup_sensorless_stub,
    &motor_startup_sensorless_init_v2,
    nullptr,
    ::inf_esc_core::init_registry::EntryKind::kCoreInit,
    /* capability_atom_id */ 0u,
    /* exec_priority      */ 45u);
