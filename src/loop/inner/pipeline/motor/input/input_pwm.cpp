/**
 * @file input_pwm.cpp
 * @brief PWM input backend TU (Core, unified motor input contract).
 *
 * Provides the unified motor input C symbols defined in api_input.hpp by
 * delegating to the platform PWM HAL declared in input_pwm.hpp. Stateless
 * apart from the platform layer's own DMA / capture state.
 *
 * Concurrency: single producer (inner loop). The unified accessors are
 * read once per tick by the snapshot builder.
 *
 * Hot path: each accessor is a single direct call into the HAL. The
 * compiler typically inlines the HAL stub on LTO builds.
 *
 * Override: an external repo can replace this TU through the CMake hook
 * inf_esc_extend_motor_input_selection if it needs a different platform
 * surface (e.g. higher-rate decoders or alternate transports). Core ABI
 * (rev_2) stays stable for those overrides.
 *
 * [placeholder-version: input_pwm.cpp v7]
 */

#include <inf_esc_core/base/types.hpp>
#include <inf_esc_core/loop/inner/pipeline/motor/input/input_pwm.hpp>

namespace pwm_detail = inf_esc_core::loop::inner::pipeline::motor::input::detail;

extern "C" {

void inf_esc_core_motor_input_api_rev_2() noexcept {
}

void inf_esc_core_motor_input_init() noexcept {
    // Linker-pinned revision gate for the platform PWM HAL: invoking the
    // noexcept rev_1 symbol forces it to be required at link time even
    // with aggressive LTO/DCE. A missing or mismatched HAL fails to link
    // instead of producing UB at runtime.
    pwm_detail::inf_esc_core_hal_pwm_api_rev_1();

    pwm_detail::inf_esc_core_hal_pwm_init();
}

inf_esc_core::base::u16 inf_esc_core_motor_input_throttle_q15() noexcept {
    return pwm_detail::inf_esc_core_hal_pwm_throttle_q15();
}

inf_esc_core::base::u16 inf_esc_core_motor_input_flags() noexcept {
    return pwm_detail::inf_esc_core_hal_pwm_flags();
}

inf_esc_core::base::u32 inf_esc_core_motor_input_erpm_q16() noexcept {
    // PWM input does not produce an electrical RPM estimate. Downstream
    // code reads ERPM from the sensor pipeline. The api_input.hpp
    // contract documents 0 as the "unavailable" sentinel.
    return 0u;
}

} // extern "C"
