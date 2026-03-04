/*
* @file input_dshot_rate600.cpp
 * @brief DShot motor input backend implementation (Core).
 *
 * This TU implements the unified motor input C symbols.
 * The specific rate (e.g., 600) is abstracted by the platform ABI calls.
 * The Board/MCU repo provides the implementation for the selected rate.
 *
 * [placeholder-version: input_dshot_rate600.cpp v8]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_input.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/input/input_dshot_rate600.hpp>

namespace dshot_detail = inf_esc_core::loop::inner::pipeline::motor::input::detail;

extern "C" {

void inf_esc_core_motor_input_api_rev_2() noexcept {}

void inf_esc_core_motor_input_init() noexcept {
    dshot_detail::inf_esc_core_hal_dshot600_init();
}

inf_esc_core::base::u16 inf_esc_core_motor_input_throttle_q15() noexcept {
    return dshot_detail::inf_esc_core_hal_dshot600_throttle_q15();
}

inf_esc_core::base::u16 inf_esc_core_motor_input_flags() noexcept {
    return dshot_detail::inf_esc_core_hal_dshot600_flags();
}

inf_esc_core::base::u32 inf_esc_core_motor_input_erpm_q16() noexcept {
    return static_cast<inf_esc_core::base::u32>(0U);
}

} // extern "C"
