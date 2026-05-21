/**
 * @file input_analog_throttle.cpp
 * @brief Analog-throttle input backend TU (Core, unified motor input contract).
 *
 * Per ADR 0008. Parallel sibling to input_pwm.cpp. Provides the
 * unified motor input C symbols defined in api_input.hpp by
 * delegating to the platform analog-throttle HAL declared in
 * input_analog_throttle.hpp. Stateless apart from the platform
 * layer's ADC sequencer / scale state.
 *
 * Concurrency: single producer (inner loop). The unified accessors
 * are read once per tick by the snapshot builder.
 *
 * Hot path: each accessor is a single direct call into the HAL. The
 * compiler typically inlines the HAL stub on LTO builds.
 *
 * Override: an external repo can replace this TU through the CMake
 * hook inf_esc_extend_motor_input_selection if it needs a different
 * platform surface (e.g. tier-conditioned bridge with median +
 * EMA filters — see esc.engine's input_analog_throttle_engine.cpp).
 * Core ABI (rev_2) stays stable for those overrides.
 *
 * [placeholder-version: input_analog_throttle.cpp v1]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/input/input_analog_throttle.hpp>

namespace at_detail = inf_esc_core::loop::inner::pipeline::motor::input::detail;

extern "C" {

void inf_esc_core_motor_input_api_rev_2() noexcept {
}

void inf_esc_core_motor_input_init() noexcept {
    // Linker-pinned revision gate for the platform analog-throttle HAL:
    // invoking the noexcept rev_1 symbol forces it to be required at
    // link time even with aggressive LTO/DCE. A missing or mismatched
    // HAL fails to link instead of producing UB at runtime.
    at_detail::inf_esc_core_hal_analog_throttle_api_rev_1();

    at_detail::inf_esc_core_hal_analog_throttle_init();
}

inf_esc_core::base::u16 inf_esc_core_motor_input_throttle_q15() noexcept {
    return at_detail::inf_esc_core_hal_analog_throttle_q15();
}

inf_esc_core::base::u16 inf_esc_core_motor_input_flags() noexcept {
    return at_detail::inf_esc_core_hal_analog_throttle_flags();
}

inf_esc_core::base::u32 inf_esc_core_motor_input_erpm_q16() noexcept {
    // Analog throttle does not produce an electrical RPM estimate.
    // Downstream code reads ERPM from the sensor pipeline. The
    // api_input.hpp contract documents 0 as the "unavailable" sentinel.
    return 0u;
}

} // extern "C"
