/*
* @file modulation_pwm.cpp
 * @brief Core modulation: maps drive or brake intent into ActuationFrame mode + duty.
 *
 * Contract:
 * - If brake_strength_q15 > 0, brake wins and drives ActuationMode::brake.
 * - Otherwise drive uses ActuationMode::drive with duty_q15 = drive_q15.
 * - Commutation layer is responsible for filling frame->phase for drive mode.
 *
 * [placeholder-version: modulation_pwm.cpp v1]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_motor.hpp>

namespace motor_api = inf_esc_core::loop::inner::pipeline::motor::api;

extern "C" {

void inf_esc_core_motor_modulation_step(
    const motor_api::ControlSnapshot* c_sn,
    inf_esc_core::base::u16 brake_strength_q15,
    motor_api::ActuationFrame* frame) noexcept {

    if (!frame) {
        return;
    }

    if (brake_strength_q15 > 0) {
        frame->mode = motor_api::ActuationMode::brake;
        frame->duty_q15 = brake_strength_q15;
        return;
    }

    frame->mode = motor_api::ActuationMode::drive;
    frame->duty_q15 = c_sn ? c_sn->drive_q15 : 0;
}

} // extern "C"
