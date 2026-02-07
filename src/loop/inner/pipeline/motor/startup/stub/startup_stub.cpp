/*
 * @file startup_stub.cpp
 * @brief Core stub implementation for sensorless startup module.
 *
 * [placeholder-version: startup_stub.cpp v1]
 */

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
    *out_frame = startup_api::ActuationFrame{};
  }
  if (out_status) {
    *out_status = startup_api::StartupSensorlessStatus{};
    out_status->startup_sensorless_active = 0;
    out_status->startup_sensorless_handoff_ready = 0;
    out_status->startup_sensorless_flags = 0;
  }
}

} // extern "C"
