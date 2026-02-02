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
 * [placeholder-version: input_dshot_rate150.cpp v5]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_input.hpp>

// Generic Platform DShot ABI (Implemented by board/MCU repo).
// The linked platform TU must match the selected Core rate.
extern "C" {
void inf_esc_platform_dshot_init() noexcept;
inf_esc_core::base::u16 inf_esc_platform_dshot_throttle_q15() noexcept;
inf_esc_core::base::u16 inf_esc_platform_dshot_flags() noexcept;
}

extern "C" {

void inf_esc_core_motor_input_api_rev_1() noexcept {}

void inf_esc_core_motor_input_init() noexcept {
    inf_esc_platform_dshot_init();
}

inf_esc_core::base::u16 inf_esc_core_motor_input_throttle_q15() noexcept {
    return inf_esc_platform_dshot_throttle_q15();
}

inf_esc_core::base::u16 inf_esc_core_motor_input_flags() noexcept {
    return inf_esc_platform_dshot_flags();
}

} // extern "C"
