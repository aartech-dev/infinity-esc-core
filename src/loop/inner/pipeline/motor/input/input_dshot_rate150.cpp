/*
* @file input_dshot_rate150.cpp
 * @brief DShot150 motor input backend TU (Core).
 *
 * Rate is fixed to DShot150 by selecting this translation unit at build time.
 * The specific rate is implemented by the linked platform TU in the board/MCU repo.
 *
 * This TU provides the unified motor input C symbols consumed by
 * <inf_esc_core/loop/inner/pipeline/motor/api/api_input.hpp>.
 *
 * [placeholder-version: input_dshot_rate150.cpp v7]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_input.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/input/input_dshot_rate150.hpp>

namespace dshot_detail = inf_esc_core::loop::inner::pipeline::motor::input::detail;

extern "C" {

void inf_esc_core_motor_input_api_rev_2() noexcept {}

void inf_esc_core_motor_input_init() noexcept {
    dshot_detail::inf_esc_core_hal_dshot150_init();
}

inf_esc_core::base::u16 inf_esc_core_motor_input_throttle_q15() noexcept {
    return dshot_detail::inf_esc_core_hal_dshot150_throttle_q15();
}

inf_esc_core::base::u16 inf_esc_core_motor_input_flags() noexcept {
    return dshot_detail::inf_esc_core_hal_dshot150_flags();
}

inf_esc_core::base::u32 inf_esc_core_motor_input_erpm_q16() noexcept {
    return static_cast<inf_esc_core::base::u32>(0U);
}

} // extern "C"
