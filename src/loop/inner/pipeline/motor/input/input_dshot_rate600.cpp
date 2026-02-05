/*
* @file input_dshot_rate600.cpp
 * @brief DShot motor input backend implementation (Core).
 *
 * This TU implements the unified motor input C symbols.
 * The specific rate (e.g., 600) is abstracted by the platform ABI calls.
 * The Board/MCU repo provides the implementation for the selected rate.
 *
 * [placeholder-version: input_dshot_rate600.cpp v6]
 */

#include <inf_esc_core/loop/inner/pipeline/motor/api/api_input.hpp>

// Generic Platform DShot ABI (Implemented by board/MCU repo).
// The rate-specific logic is encapsulated in the linked platform TU.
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
