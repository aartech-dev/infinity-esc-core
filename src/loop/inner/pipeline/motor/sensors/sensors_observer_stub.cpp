/**
 * @file sensors_observer_stub.cpp
 * @brief Observer stub sensors backend TU (Core).
 *
 * Default mock TU selected for host builds or bring-up when neither a hall
 * nor a sensorless observer backend is configured. Always returns sector 0,
 * flags 0, angle 0, angle_valid 0 — a defined, neutral baseline.
 *
 * [placeholder-version: sensors_observer_stub.cpp v6]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_sensors.hpp>

extern "C" {

void inf_esc_core_motor_sensors_api_rev_1() noexcept {}

void inf_esc_core_motor_sensors_api_rev_2() noexcept {}

void inf_esc_core_motor_sensors_init() noexcept {}

void inf_esc_core_motor_sensors_configure(
    const inf_esc_core::loop::inner::pipeline::api::PipelineConfigSnapshot* /*cfg*/) noexcept {
}

inf_esc_core::base::u8 inf_esc_core_motor_sensors_sector_0_5() noexcept {
    return 0;
}

inf_esc_core::base::u16 inf_esc_core_motor_sensors_flags() noexcept {
    return 0;
}

inf_esc_core::base::u16 inf_esc_core_motor_sensors_angle_q16() noexcept {
    return 0;
}

inf_esc_core::base::u8 inf_esc_core_motor_sensors_angle_valid() noexcept {
    return 0;
}

} // extern "C"
