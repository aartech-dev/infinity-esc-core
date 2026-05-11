/**
 * @file input_can.cpp
 * @brief CAN input backend TU (Core, unified motor input contract).
 *
 * Provides the unified motor input C symbols defined in api_input.hpp by
 * delegating to the platform CAN HAL declared in input_can.hpp. Stateless
 * apart from the platform layer's own CAN driver / mailbox state.
 *
 * Concurrency: single producer (inner loop). The unified accessors are
 * read once per tick by the snapshot builder.
 *
 * Hot path: each accessor is a single direct call into the HAL. The
 * compiler typically inlines the HAL stub on LTO builds.
 *
 * [placeholder-version: input_can.cpp v7]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/input/input_can.hpp>

namespace can_detail = inf_esc_core::loop::inner::pipeline::motor::input::detail;

extern "C" {

void inf_esc_core_motor_input_api_rev_2() noexcept {}

void inf_esc_core_motor_input_init() noexcept {
    // Linker-pinned revision gate for the platform CAN HAL: invoking the
    // noexcept rev_1 symbol forces it to be required at link time even
    // with aggressive LTO/DCE. A missing or mismatched HAL fails to link
    // instead of producing UB at runtime.
    can_detail::inf_esc_core_hal_can_api_rev_1();

    can_detail::inf_esc_core_hal_can_init();
}

inf_esc_core::base::u16 inf_esc_core_motor_input_throttle_q15() noexcept {
    return can_detail::inf_esc_core_hal_can_throttle_q15();
}

inf_esc_core::base::u16 inf_esc_core_motor_input_flags() noexcept {
    return can_detail::inf_esc_core_hal_can_flags();
}

inf_esc_core::base::u32 inf_esc_core_motor_input_erpm_q16() noexcept {
    // CAN frames may carry an ERPM field, but Core treats throttle as the
    // only normative input. Downstream code reads ERPM from the sensor
    // pipeline. api_input.hpp documents 0 as the "unavailable" sentinel.
    return 0u;
}

} // extern "C"
