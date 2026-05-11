#pragma once
/**
 * @file mock_motor_scheme_step.hpp
 * @brief Test-side mock for inf_esc_core_motor_scheme_step (and _init).
 *
 * Sensorless startup TUs (and integration tests) call into the motor
 * scheme step ABI which is normally provided by the selected commutation
 * backend. For host tests we substitute a controllable mock so we can:
 *   - count how many times scheme_step was invoked,
 *   - inspect the most recent SensorsSnapshot the call passed,
 *   - inject a deterministic ActuationFrame pattern based on sector.
 *
 * [placeholder-version: mock_motor_scheme_step.hpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>

namespace inf_test::mock_scheme {

    using inf_esc_core::loop::inner::pipeline::motor::api::ActuationFrame;
    using inf_esc_core::loop::inner::pipeline::motor::api::ControlSnapshot;
    using inf_esc_core::loop::inner::pipeline::motor::api::InputSnapshot;
    using inf_esc_core::loop::inner::pipeline::motor::api::SensorsSnapshot;
    using inf_esc_core::base::u32;
    using inf_esc_core::base::u8;

    // Reset mock state to a clean slate.
    void reset() noexcept;

    // How many times scheme_step has been invoked since last reset.
    u32 step_call_count() noexcept;

    // The sector value passed by the most recent scheme_step caller (0xFF
    // sentinel before the first call).
    u8 last_sector() noexcept;

} // namespace inf_test::mock_scheme
